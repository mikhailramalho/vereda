#include "analysis/writes.h"
#include "analysis/andersen.h"
#include "analysis/global_pointer_slots.h"
#include "ir/guarded_range.h"
#include "ir/callee.h"
#include "util/assert.h"
#include "util/unsupported.h"

#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/ScopeExit.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Analysis/CaptureTracking.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/KnownBits.h>

using namespace llvm;

namespace vereda::analysis {

bool inductionExternal(const CallBase &c) {
  const Function *f = ir::calledFunction(c);
  if (!f || !f->isDeclaration() || f->isIntrinsic())
    return false;
  StringRef n = f->getName();
  if (n == "malloc" || n == "calloc" || n == "realloc" || n == "free" ||
      (n.starts_with("__vereda_") && !n.starts_with("__vereda_unknown_target")))
    return false;
  return true;
}

namespace {

struct LocalInteger {
  const AllocaInst *object;
  uint64_t low, high, size;
};

// Carry explicit branch bounds through modular index arithmetic. Query
// each operand at its use, so a check of a previous load or loop iteration
// cannot constrain an unrelated value. Ignore no-wrap and poison promises.
static ConstantRange indexRange(const Value *v, const Instruction *use,
                                DominatorTree &dt, unsigned depth = 0) {
  auto range = ir::guardedRange(v, use->getParent(), nullptr, dt);
  auto *i = dyn_cast<Instruction>(v);
  if (!i || depth >= 16)
    return range;
  if (isa<ZExtInst, SExtInst, TruncInst>(i))
    return range.intersectWith(indexRange(i->getOperand(0), i, dt, depth + 1)
                                   .castOp(Instruction::CastOps(i->getOpcode()), range.getBitWidth()));
  if (auto *op = dyn_cast<BinaryOperator>(i))
    if (auto *k = dyn_cast<ConstantInt>(op->getOperand(1))) {
      unsigned code = op->getOpcode();
      if (code == Instruction::Mul || code == Instruction::Add || code == Instruction::Sub ||
          (code == Instruction::Shl && k->getValue().ult(range.getBitWidth())))
        return range.intersectWith(indexRange(op->getOperand(0), op, dt, depth + 1)
                                       .binaryOp(op->getOpcode(), ConstantRange(k->getValue())));
    }
  return range;
}

// A full-width address plus an offset that cannot leave its stack object.
// Bound every intermediate offset too; never infer provenance from a use alone.
std::optional<LocalInteger> localInteger(const Value *v, std::optional<DominatorTree> &dt,
                                         unsigned depth,
                                         const Value *formal = nullptr,
                                         const AllocaInst *actual = nullptr) {
  auto *i = dyn_cast<Instruction>(v);
  if (!i || depth >= 16)
    return std::nullopt;
  const DataLayout &dl = i->getModule()->getDataLayout();
  unsigned bits = dl.getPointerSizeInBits();
  if (!v->getType()->isIntegerTy(bits) || bits > 64)
    return std::nullopt;
  if (auto *cast = dyn_cast<PtrToIntInst>(i)) {
    if (cast->getPointerAddressSpace())
      return std::nullopt;
    APInt offset(bits, 0);
    const Value *root = cast->getPointerOperand()->stripAndAccumulateConstantOffsets(
        dl, offset, /*AllowNonInbounds=*/true);
    auto *a = root == formal ? actual : dyn_cast<AllocaInst>(root);
    if (!a || !a->isStaticAlloca() ||
        (root != formal && a->getFunction() != i->getFunction()) ||
        offset.isNegative())
      return std::nullopt;
    auto size = a->getAllocationSize(dl);
    if (!size || size->isScalable() || offset.ugt(size->getFixedValue()))
      return std::nullopt;
    return LocalInteger{a, offset.getZExtValue(), offset.getZExtValue(),
                        size->getFixedValue()};
  }
  if (i->getOpcode() != Instruction::Add && i->getOpcode() != Instruction::Sub &&
      i->getOpcode() != Instruction::Or)
    return std::nullopt;
  auto base = localInteger(i->getOperand(0), dt, depth + 1, formal, actual);
  const Value *delta = i->getOperand(1);
  if (!base && (i->getOpcode() == Instruction::Add || i->getOpcode() == Instruction::Or)) {
    base = localInteger(i->getOperand(1), dt, depth + 1, formal, actual);
    delta = i->getOperand(0);
  }
  if (!base)
    return std::nullopt;
  KnownBits known = computeKnownBits(delta, dl, nullptr, nullptr, nullptr,
                                    /*UseInstrInfo=*/false);
  if (known.hasConflict())
    return std::nullopt;
  uint64_t low = known.getMinValue().getZExtValue();
  uint64_t high = known.getMaxValue().getZExtValue();
  uint64_t available = i->getOpcode() == Instruction::Sub ? base->low : base->size - base->high;
  if (high > available && i->getOpcode() != Instruction::Or) {
    if (!dt)
      dt.emplace(*const_cast<Function *>(i->getFunction()));
    auto range = indexRange(delta, i, *dt);
    if (range.isEmptySet())
      return std::nullopt;
    low = std::max(low, range.getUnsignedMin().getZExtValue());
    high = std::min(high, range.getUnsignedMax().getZExtValue());
    if (low > high)
      return std::nullopt;
  }
  if (i->getOpcode() == Instruction::Or) {
    // OR is addition only when every set bit is known zero in the address.
    // A fixed offset below the allocation's alignment determines its low bits;
    // do not rely on the instruction's disjoint/poison promise.
    uint64_t align = base->object->getAlign().value();
    if (base->low != base->high || base->low >= align || high >= align ||
        (base->low & ~known.Zero.getZExtValue()))
      return std::nullopt;
  }
  if (i->getOpcode() == Instruction::Add || i->getOpcode() == Instruction::Or) {
    if (high > base->size - base->high)
      return std::nullopt;
    base->low += low;
    base->high += high;
  } else {
    if (high > base->low)
      return std::nullopt;
    base->low -= high;
    base->high -= low;
  }
  return base;
}

std::optional<LocalInteger> localInteger(const Value *v, const Value *formal = nullptr,
                                         const AllocaInst *actual = nullptr) {
  // Recursive operands are SSA values in the same function.
  std::optional<DominatorTree> dt;
  return localInteger(v, dt, 0, formal, actual);
}

} // namespace

const AllocaInst *frameLocalAddress(const Value *v) {
  auto *cast = dyn_cast<IntToPtrInst>(v);
  if (!cast || cast->getAddressSpace())
    return nullptr;
  auto local = localInteger(cast->getOperand(0));
  return local && local->object->getFunction() == cast->getFunction()
             ? local->object : nullptr;
}

static bool privateArguments(const AllocaInst *a, bool unread = false);

// A pointer stored here cannot be observed. Even a noncaptured container
// could export a copy of its bytes, so audit its readers as well.
static bool unreadLocal(const Value *slot, const Function *owner) {
  APInt offset(owner->getDataLayout().getPointerSizeInBits(), 0);
  const Value *root = slot->stripAndAccumulateConstantOffsets(
      owner->getDataLayout(), offset, true);
  auto *a = dyn_cast<AllocaInst>(root);
  if (!a)
    a = frameLocalAddress(root);
  return a && a->isStaticAlloca() && a->getFunction() == owner &&
         privateArguments(a, true);
}

// LLVM allows a volatile access to expose its address to the environment.
// The walker models these stack accesses as ordinary memory operations.
// Only the address operand stays private. Even in a self-store, the value
// operand must still be visited independently.
bool volatileAddressUse(const Use *u) {
  if (auto *load = dyn_cast<LoadInst>(u->getUser()))
    return load->isVolatile() && !load->isAtomic();
  if (auto *store = dyn_cast<StoreInst>(u->getUser()))
    return store->isVolatile() && !store->isAtomic() &&
           u == &store->getOperandUse(StoreInst::getPointerOperandIndex());
  return false;
}

namespace {
struct LocalCaptureTracker : CaptureTracker {
  bool escaped = false;
  void tooManyUses() override { escaped = true; }
  bool shouldExplore(const Use *u) override { return !volatileAddressUse(u); }
  Action captured(const Use *, UseCaptureInfo ci) override {
    escaped |= capturesAnything(ci.UseCC);
    return escaped ? Stop : Continue;
  }
};
} // namespace

bool localAddressCaptured(const AllocaInst *a) {
  LocalCaptureTracker tracker;
  PointerMayBeCaptured(a, &tracker);
  return tracker.escaped;
}

// Extra arguments cannot be read in a body without va_start or forwarding.
// For named arguments inspect the actual body, including uses returning bits
// of a loaded value that LLVM's pointer capture tracking would not follow.
static bool unusedArgument(const Use &u) {
  auto *c = dyn_cast<CallBase>(u.getUser());
  if (!c || !c->isArgOperand(&u))
    return false;
  auto *f = ir::calledFunction(*c);
  if (!f || f->isDeclaration() || f->getFunctionType() != c->getFunctionType())
    return false;
  unsigned n = c->getArgOperandNo(&u);
  if (n < f->arg_size())
    return f->getArg(n)->use_empty();
  return f->isVarArg() && llvm::none_of(instructions(*f), [](const Instruction &i) {
    auto *call = dyn_cast<CallBase>(&i);
    return isa<VAArgInst>(i) || (call && (call->isMustTailCall() ||
           call->getIntrinsicID() == Intrinsic::vastart));
  });
}

// A direct call may use the address internally without exporting it. Follow
// exact base arguments through their definitions. A linked object may store
// its own address provided no reader can observe even part of that address.
static bool privateArguments(const AllocaInst *a, bool unread) {
  SmallVector<const Value *, 8> pending{a};
  SmallPtrSet<const Value *, 16> visited;
  bool linked = false, observed = false;
  while (!pending.empty()) {
    const Value *base = pending.pop_back_val();
    if (!visited.insert(base).second)
      continue;
    SmallVector<const Value *, 8> work{base};
    SmallPtrSet<const Value *, 32> seen;
    auto local = [&](const Value *v) {
      auto b = localInteger(v, base, a);
      return b && b->object == a;
    };
    while (!work.empty()) {
      const Value *v = work.pop_back_val();
      if (!seen.insert(v).second)
        continue;
      for (const Use &u : v->uses()) {
        auto *i = dyn_cast<Instruction>(u.getUser());
        if (!i)
          return false;
        if ((v->getType()->isPointerTy() &&
             isa<GetElementPtrInst, BitCastInst, PHINode, SelectInst>(i)) ||
            (i->getType()->isIntegerTy() && local(i)) ||
            (isa<IntToPtrInst>(i) && !i->getType()->getPointerAddressSpace() && local(v))) {
          work.push_back(i);
          continue;
        }
        if (!v->getType()->isPointerTy())
          return false;
        if (auto *l = dyn_cast<LoadInst>(i)) {
          observed |= !llvm::all_of(l->uses(), unusedArgument);
          continue;
        }
        if (auto *s = dyn_cast<StoreInst>(i)) {
          if (u.getOperandNo() == StoreInst::getPointerOperandIndex())
            continue;
          const Value *dst = s->getPointerOperand();
          if (!unread && unreadLocal(dst, i->getFunction()))
            continue;
          auto *cast = dyn_cast<IntToPtrInst>(dst);
          if (dst != base && !(cast && !cast->getAddressSpace() && local(cast->getOperand(0))))
            return false;
          linked = true;
          continue;
        }
        // Testing an optional output parameter for null reveals no
        // address bits of the exact stack base passed to this helper.
        if (auto *cmp = dyn_cast<ICmpInst>(i);
            cmp && v == base && cmp->isEquality() &&
            isa<ConstantPointerNull>(cmp->getOperand(1 - u.getOperandNo())))
          continue;
        auto *c = dyn_cast<CallBase>(i);
        if (!c || !c->isArgOperand(&u))
          return false;
        unsigned n = c->getArgOperandNo(&u);
        auto *f = ir::calledFunction(*c);
        if (isa<LifetimeIntrinsic, MemSetInst>(c) ||
            c->getIntrinsicID() == Intrinsic::objectsize ||
            (f && f->isDeclaration() && f->getName() == "__vereda_uninitialised") ||
            (c->doesNotCapture(n) && c->doesNotAccessMemory(n)) ||
            unusedArgument(u))
          continue;
        // Noncapture concerns the argument itself. A read through it
        // could still export a stored link, including via a byte copy.
        if (f && f->isDeclaration() && c->doesNotCapture(n)) {
          observed |= !c->onlyAccessesInaccessibleMemory() && !c->onlyWritesMemory(n);
          continue;
        }
        if (f && ir::hasLibrarySemantics(*f)) {
          StringRef fnName = ir::libraryName(*f);
          if (is_contained<StringRef>({"strlen", "strnlen", "strcmp", "strncmp", "strcasecmp",
                                       "strncasecmp", "memcmp", "bcmp"},
                                      fnName)) {
            observed = true;
            continue;
          }
          if (isa<MemTransferInst>(c) ||
              is_contained<StringRef>({"strcpy", "strncpy", "strcat", "strncat", "memcpy",
                                       "memmove"},
                                      fnName)) {
            if (n == 1 || fnName == "strcat" || fnName == "strncat")
              observed = true;
            if (n == 0 && !c->use_empty() && c->getType()->isPointerTy())
              work.push_back(c);
            continue;
          }
        }
        if (v != base || !f || f->isDeclaration() || f->getFunctionType() != c->getFunctionType() ||
            n >= f->arg_size() || c->paramHasAttr(n, Attribute::ByVal))
          return false;
        pending.push_back(f->getArg(n));
      }
    }
  }
  return (!linked && !unread) || !observed;
}

bool framePrivateLocal(const AllocaInst *a) {
  if (!a->isStaticAlloca())
    return false;
  if (!localAddressCaptured(a))
    return true;
  struct Tracker : LocalCaptureTracker {
    const AllocaInst *a;
    SmallPtrSet<const Value *, 32> seen;
    explicit Tracker(const AllocaInst *a) : a(a) {}
    bool addresses(const Value *root) {
      SmallVector<const Value *, 8> work{root};
      SmallPtrSet<const Value *, 16> pointers;
      while (!work.empty()) {
        const Value *v = work.pop_back_val();
        if (!pointers.insert(v).second)
          continue;
        for (const Use &use : v->uses()) {
          auto *i = dyn_cast<Instruction>(use.getUser());
          if (!i || i->getFunction() != a->getFunction())
            return false;
          if (isa<GetElementPtrInst, BitCastInst>(i))
            work.push_back(i);
          else if (auto *load = dyn_cast<LoadInst>(i);
                   load && &use == &load->getOperandUse(0))
            continue;
          else if (auto *store = dyn_cast<StoreInst>(i);
                   store && &use == &store->getOperandUse(1))
            continue;
          else
            return false;
        }
      }
      return true;
    }
    bool integers(const Value *root) {
      SmallVector<const Value *, 8> work{root};
      while (!work.empty()) {
        const Value *v = work.pop_back_val();
        if (!seen.insert(v).second)
          continue;
        for (const User *u : v->users()) {
          auto *i = dyn_cast<Instruction>(u);
          if (!i || i->getFunction() != a->getFunction())
            return false;
          if (isa<IntToPtrInst>(i)) {
            if (frameLocalAddress(i) != a || !addresses(i))
              return false;
          } else if (i->getOpcode() == Instruction::Add ||
                     i->getOpcode() == Instruction::Sub ||
                     i->getOpcode() == Instruction::Or) {
            auto local = localInteger(i);
            if (!local || local->object != a)
              return false;
            work.push_back(i);
          } else {
            return false;
          }
        }
      }
      return true;
    }
    Action captured(const Use *u, UseCaptureInfo ci) override {
      if (auto *cast = dyn_cast<PtrToIntInst>(u->getUser())) {
        auto local = localInteger(cast);
        escaped |= !local || local->object != a || !integers(cast);
        return escaped ? Stop : ContinueIgnoringReturn;
      }
      if (auto *store = dyn_cast<StoreInst>(u->getUser());
          store && u == &store->getOperandUse(0) &&
          unreadLocal(store->getPointerOperand(), a->getFunction()))
        return ContinueIgnoringReturn;
      return LocalCaptureTracker::captured(u, ci);
    }
  } tracker(a);
  PointerMayBeCaptured(a, &tracker);
  return !tracker.escaped || privateArguments(a);
}

// The bodyless functions the walker models as writing no memory the loop
// had before: checks, assumptions, nondet values, allocation, and the
// intrinsics it ignores.
bool writesNothing(StringRef name, unsigned args) {
  return (name.starts_with("__VERIFIER_nondet_") &&
          name != "__VERIFIER_nondet_memory") ||
         name == "__VERIFIER_assume" || name == "__VERIFIER_assert" ||
         (name == "assert" && args == 1) || name == "reach_error" ||
         name == "__VERIFIER_error" || name == "__vereda_error_label" ||
         isAssertFail(name, args) || name == "abort" || name == "exit" ||
         name == "_Exit" || name == "malloc" || name == "calloc" ||
         name == "free" || name.starts_with("__vereda_check_") ||
         name == "__vereda_uninitialised" || name == "__vereda_object_size" ||
         name == "__vereda_c_locale" || name == "__vereda_threaded" ||
         name == "__vereda_library_held" || name == "__VERIFIER_is_allocated" ||
         name == "__VERIFIER_pointer_object" || name == "__VERIFIER_pointer_offset" ||
         // The walker turns this trap into a check, with no memory write.
         name == "llvm.ubsantrap" ||
         // The failing branch carries the nonnull test. The walker reports
         // it without reading the diagnostic descriptor or changing memory.
         name == "__ubsan_handle_nonnull_arg" ||
         name == "__ubsan_handle_divrem_overflow_abort" ||
         name == "__ubsan_handle_invalid_builtin_abort" ||
         name == "__ubsan_handle_float_cast_overflow_abort" ||
         name.starts_with("llvm.lifetime") ||
         name.starts_with("llvm.stacksave") ||
         name.starts_with("llvm.stackrestore");
}

// At a header, prove that two carried pointers can coincide only at
// null. Follow simultaneous assignments together, including cycles of
// swaps. A backedge either preserves a pair in this relation or supplies
// two different live allocations. All outside inputs must be null.
bool distinctGenerations(const Loop &loop, const PHINode &left, const PHINode &right) {
  using Pair = std::pair<const Value *, const Value *>;
  SmallVector<Pair, 8> work{{&left, &right}};
  DenseSet<Pair> seen;
  const BasicBlock *header = loop.getHeader();
  while (!work.empty()) {
    auto [x, y] = work.pop_back_val();
    if (isa<ConstantPointerNull>(x) || isa<ConstantPointerNull>(y) ||
        !seen.insert({x, y}).second)
      continue;
    if (x == y)
      return false;
    auto *a = dyn_cast<PHINode>(x);
    auto *b = dyn_cast<PHINode>(y);
    if (a && b && a->getParent() == b->getParent()) {
      for (unsigned i = 0; i < a->getNumIncomingValues(); ++i)
        work.emplace_back(a->getIncomingValue(i),
                          b->getIncomingValueForBlock(a->getIncomingBlock(i)));
      continue;
    }
    auto expand = [&](const Value *v, const Value *other) {
      if (auto *phi = dyn_cast<PHINode>(v); phi && phi->getParent() != header) {
        for (auto &incoming : phi->incoming_values())
          work.emplace_back(incoming.get(), other);
        return true;
      }
      if (auto *select = dyn_cast<SelectInst>(v)) {
        work.emplace_back(select->getTrueValue(), other);
        work.emplace_back(select->getFalseValue(), other);
        return true;
      }
      return false;
    };
    if (expand(x, y) || expand(y, x))
      continue;
    // The origin check admits only direct allocators, PHIs and
    // selects here. An allocation this iteration is newer than any
    // header value, even when both come from the same instruction.
    if (!isa<CallBase>(x) && !isa<CallBase>(y))
      return false;
  }
  return true;
}

// Require a successful allocation on every path to a store. In particular,
// an unchecked store through null plus an offset is not a fresh write.
static bool afterSuccess(const CallBase &site, const StoreInst &store,
                         const DominatorTree &dt) {
  for (auto *user : site.users()) {
    auto *cmp = dyn_cast<ICmpInst>(user);
    if (!cmp || !cmp->isEquality() || !isa<ConstantPointerNull>(cmp->getOperand(1)))
      continue;
    for (auto *u : cmp->users()) {
      auto *br = dyn_cast<CondBrInst>(u);
      if (!br || br->getCondition() != cmp)
        continue;
      unsigned success = cmp->getPredicate() == ICmpInst::ICMP_EQ ? 1 : 0;
      BasicBlockEdge edge(br->getParent(), br->getSuccessor(success));
      if (br->getSuccessor(0) != br->getSuccessor(1) && dt.dominates(edge, store.getParent()))
        return true;
    }
  }
  return false;
}

SmallVector<const Value *, 4>
generationValues(const Loop &loop, const DominatorTree &dt, const LoadInst &load,
                 const SmallPtrSetImpl<const CallBase *> &sites, uint64_t extent, uint64_t field) {
  const DataLayout &dl = load.getDataLayout();
  uint64_t bytes = dl.getTypeStoreSize(load.getType()).getFixedValue();
  if (field > extent || bytes > extent - field)
    return {};
  SmallPtrSet<const CallBase *, 4> initialized;
  SmallSetVector<const Value *, 4> values;
  // No release, unknown effect or write to an older object is allowed.
  // Every write must target a fresh allocation from this same iteration.
  for (auto *bb : loop.blocks())
    for (const Instruction &i : *bb) {
      if (auto *call = dyn_cast<CallBase>(&i)) {
        auto *f = call->getCalledFunction();
        if (!f || !f->isDeclaration() || call->hasOperandBundles() ||
            !writesNothing(f->getName(), call->arg_size()) || f->getName() == "free" ||
            f->getName().starts_with("llvm.lifetime"))
          return {};
        continue;
      }
      if (!i.mayWriteToMemory())
        continue;
      auto *store = dyn_cast<StoreInst>(&i);
      if (!store || !store->isSimple() || store->getPointerAddressSpace())
        return {};
      APInt at(dl.getIndexSizeInBits(0), 0);
      auto *site = dyn_cast<CallBase>(
          store->getPointerOperand()->stripAndAccumulateConstantOffsets(dl, at, true));
      if (!site || !sites.contains(site) || !afterSuccess(*site, *store, dt))
        return {};
      auto *value = store->getValueOperand();
      auto size = dl.getTypeStoreSize(value->getType());
      if (size.isScalable() || at.ugt(extent) || size.getFixedValue() > extent - at.getZExtValue())
        return {};
      if (at.getZExtValue() + size.getFixedValue() <= field ||
          field + bytes <= at.getZExtValue())
        continue;
      if (at != field || value->getType() != load.getType())
        return {};
      // Record every overlapping write. Even a conditional overwrite
      // after initialization contributes all of its possible values.
      SmallVector<const Value *, 4> pending{value};
      SmallPtrSet<const Value *, 4> seen;
      while (!pending.empty()) {
        const Value *v = pending.pop_back_val();
        if (!seen.insert(v).second)
          continue;
        if (auto *sel = dyn_cast<SelectInst>(v)) {
          pending.push_back(sel->getTrueValue());
          pending.push_back(sel->getFalseValue());
        } else if (auto *phi = dyn_cast<PHINode>(v);
                   phi && phi->getType()->isPointerTy() && loop.contains(phi)) {
          if (phi->getParent() == loop.getHeader())
            values.insert(phi);
          else
            for (const auto &incoming : phi->incoming_values())
              pending.push_back(incoming.get());
        } else if (isa<ConstantInt, Argument, ConstantPointerNull>(v))
          values.insert(v);
        else
          return {};
      }
      // All paths from this call to the header value begin with a
      // PHI or select. Check the incoming edge, since allocation failure
      // may bypass the store and forward the old pointer instead.
      if (llvm::all_of(site->uses(), [&](const Use &u) {
            return !isa<PHINode, SelectInst>(u.getUser()) || dt.dominates(store, u);
          }))
        initialized.insert(site);
    }
  if (initialized.size() != sites.size())
    return {};
  return {values.begin(), values.end()};
}

namespace {

// Collect every operand whose provenance a modeled scalar can carry.
// Success with no operands means no object tag, even if the numeric value
// depends on state. Memory effects of the call are checked separately.
bool scalarSources(const CallBase &call, const Function &f,
                   SmallVectorImpl<const Value *> &work) {
  if (call.getFunctionType() != f.getFunctionType() || call.hasOperandBundles())
    return false;
  StringRef name = ir::libraryName(f);
  if ((name.starts_with("__VERIFIER_nondet_") && name != "__VERIFIER_nondet_memory") ||
      name.starts_with("__vereda_unknown_target"))
    return true;
  // These models return a literal or select between zero and one.
  if (name == "__vereda_threaded" || name == "__vereda_c_locale")
    return call.getType()->isIntegerTy() && call.arg_empty();

  // Consult LLVM's intrinsic contract, never memory attributes asserted
  // by a caller. A numeric operation can forward any of its arguments.
  if (f.getIntrinsicID() != Intrinsic::not_intrinsic &&
      Intrinsic::getAttributes(f.getContext(), f.getIntrinsicID(), f.getFunctionType())
          .getMemoryEffects().doesNotAccessMemory()) {
    for (const Value *arg : call.args())
      if (!arg->getType()->isMetadataTy())
        work.push_back(arg);
    return true;
  }

  // The loader certifies the library signature and constant format.
  // scan returns a fresh count or selects assignment counts and EOF.
  // printed can propagate a width or precision, so follow the variadic
  // operands. A string source then keeps the conservative memory case.
  if (call.getMetadata("vereda.write.roots")) {
    if (!name.consume_front("__isoc99_"))
      name.consume_front("__isoc23_");
    if (is_contained<StringRef>({"scanf", "fscanf", "sscanf"}, name))
      return true;
    if (is_contained<StringRef>({"printf", "fprintf", "dprintf"}, name)) {
      for (unsigned i = f.arg_size(); i < call.arg_size(); ++i)
        work.push_back(call.getArgOperand(i));
      return true;
    }
  }
  // Object extents, string operations and unclassified declarations
  // may depend on object metadata or bytes beyond their SSA arguments.
  return false;
}

// A scalar type alone does not exclude provenance: an integer load or a
// ptrtoint followed by arithmetic can carry an object ID into memory. Only
// expressions built from literal/fresh scalars and SSA operations on them
// supply a structural proof that stores cannot add edges to the external
// closure. Callee formals require every actual in the complete loop call
// graph; the loop owner's formals have no such proof.
using Callers = DenseMap<const Function *, SmallVector<const CallBase *, 4>>;
bool storedProvenance(const Value *root, const Function *owner, const Callers &callers) {
  SmallVector<const Value *, 8> work{root};
  SmallPtrSet<const Value *, 16> seen;
  while (!work.empty()) {
    const Value *v = work.pop_back_val();
    if (!seen.insert(v).second || isa<BasicBlock, ConstantInt, ConstantFP>(v))
      continue;
    if (v->getType()->isPointerTy() || isa<LoadInst>(v))
      return true;
    if (auto *a = dyn_cast<Argument>(v)) {
      auto found = callers.find(a->getParent());
      if (a->getParent() == owner || found == callers.end())
        return true;
      for (const CallBase *call : found->second) {
        const Value *actual = ir::calledArgument(*call, *a);
        if (!actual)
          return true;
        work.push_back(actual);
      }
      continue;
    }
    if (auto *c = dyn_cast<CallBase>(v)) {
      const Function *f = ir::calledFunction(*c);
      if (!f || !(c->getType()->isIntegerTy() || c->getType()->isFloatingPointTy()))
        return true;
      if (f->isDeclaration()) {
        if (!scalarSources(*c, *f, work))
          return true;
        continue;
      }
      // Follow every return just like an SSA merge. This exact site must
      // belong to the scanned graph. A preheader call to the same helper
      // could otherwise borrow the loop's proof for its arguments.
      auto sites = callers.find(f);
      if (sites == callers.end() || !is_contained(sites->second, c) ||
          c->getType() != f->getReturnType())
        return true;
      for (const BasicBlock &bb : *f)
        if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
          work.push_back(ret->getReturnValue());
      continue;
    }
    if (auto *i = dyn_cast<Instruction>(v)) {
      for (const Value *op : i->operands())
        work.push_back(op);
    } else
      return true;
  }
  return false;
}

struct Writes {
  SlotMerges merges;
  const Loop &l;
  LoopWrites result;
  std::string extendedError;
  SmallVector<const AllocaInst *, 4> calleeLocals;
  DenseMap<const Function *, SmallVector<const Function *, 4>> calls;
  SmallVector<const CallBase *, 8> callSites;
  SmallSetVector<const Argument *, 4> formals;
  SmallSetVector<const Value *, 4> foreignRoots;
  SmallPtrSet<const Function *, 8> walked;
  SmallVector<const Function *, 8> pending;

  explicit Writes(const Loop &loop) : l(loop) {}

  void rejectExtended(std::string error) {
    if (extendedError.empty())
      extendedError = std::move(error);
  }

  void instruction(const Instruction &inst, bool inCallee = false) {
    if (auto *a = dyn_cast<AllocaInst>(&inst)) {
      result.directStoresOnly = false;
      if (!inCallee || !a->isStaticAlloca())
        rejectExtended("a loop transition with an allocation in its body");
      else
        calleeLocals.push_back(a);
    }
    SmallVector<const Value *, 2> targets;
    if (auto *s = dyn_cast<StoreInst>(&inst)) {
      result.directStoresOnly &= !inCallee;
      result.stores.push_back(s);
      targets.push_back(s->getPointerOperand());
    }
    else if (auto *a = dyn_cast<AtomicRMWInst>(&inst)) {
      result.directStoresOnly = false;
      targets.push_back(a->getPointerOperand());
    }
    else if (auto *x = dyn_cast<AtomicCmpXchgInst>(&inst)) {
      result.directStoresOnly = false;
      targets.push_back(x->getPointerOperand());
    }
    else if (auto *c = dyn_cast<CallBase>(&inst))
      call(*c, targets);
    // LLVM calls volatile loads side effects, but the walker only reads
    // memory for them. The puts and fputs models use one to check s.
    else if (isa<LoadInst>(inst) && !cast<LoadInst>(inst).isAtomic())
      return;
    else if (inst.mayWriteToMemory())
      throw Unsupported("a loop transition over " + std::string(inst.getOpcodeName()));
    for (const Value *p : targets) {
      SmallVector<const Value *, 4> under;
      getUnderlyingObjects(p, under);
      for (const Value *o : under) {
        auto *a = dyn_cast<AllocaInst>(o);
        // Unlike an arbitrary inttoptr, this address provably stays in the
        // callee's local range. The call audit separately proves no escape.
        if (!a && inCallee)
          a = frameLocalAddress(o);
        if (isa<GlobalVariable>(o) || (a && a->getFunction() == l.getHeader()->getParent() &&
                                     !l.contains(a)))
          result.objects.insert(o);
        else if (!a) {
          // A pointer loaded from a global slot names the same slot in
          // every frame. The walker reads it at the loop's start and
          // refuses unless the havoc plan leaves the slot unwritten. Direct
          // stores and callee stores use the same pointer-root policy.
          if (auto *load = dyn_cast<LoadInst>(o);
              load && isa<GlobalVariable>(load->getPointerOperand())) {
            result.pointerRoots.insert(o);
            continue;
          }
          // Enumerate the source addresses, never assume the initial
          // targets. The walker reads the slots from this frame and
          // checks each of them against the complete havoc plan.
          if (auto *load = dyn_cast<LoadInst>(o);
              load && !inCallee && l.contains(load) &&
              isa<Instruction>(load->getPointerOperand()) &&
              l.contains(cast<Instruction>(load->getPointerOperand()))) {
            auto slots = globalPointerSlots(merges, *load);
            if (!slots.empty()) {
              for (auto [object, offset] : slots)
                result.pointerSlots.push_back({object, offset, load});
              continue;
            }
          }
          if (inCallee) {
            if (auto *arg = dyn_cast<Argument>(o)) {
              result.usesMappedRoots = true;
              formals.insert(arg);
              continue;
            }
            // A pointer loaded from a global slot names the same slot in
            // every frame. The walker reads it at the loop's start and
            // refuses unless the havoc plan leaves the slot unwritten, as for
            // such a load in the loop's own body.
            if (auto *load = dyn_cast<LoadInst>(o);
                load && isa<GlobalVariable>(load->getPointerOperand())) {
              result.pointerRoots.insert(o);
              continue;
            }
            result.usesMappedRoots = true;
            foreignRoots.insert(o);
            continue;
          }
          result.pointerRoots.insert(o);
        }
      }
    }
  }

  void call(const CallBase &c, SmallVectorImpl<const Value *> &targets) {
    if (c.isInlineAsm()) {
      auto memory = ir::asmMemory(c);
      if (!memory)
        throw Unsupported("a loop transition over jumping inline assembly");
      if (!memory->mayWrite())
        return;
      if (memory->clobber) {
        targets.clear();
        unsigned width = c.getModule()->getDataLayout().getPointerSizeInBits();
        for (const Value *a : c.args()) {
          if (a->getType()->isPointerTy())
            targets.push_back(a);
          else if (a->getType()->isIntegerTy() && !isa<ConstantInt>(a) &&
                   a->getType()->getIntegerBitWidth() >= width)
            throw Unsupported("a loop transition over inline assembly with an integer address");
        }
        for (auto *g : ir::asmMutableGlobals(c))
          targets.push_back(g);
      } else {
        targets.append(memory->outputs.begin(), memory->outputs.end());
      }
      result.asmEffects = true;
      result.directStoresOnly = false;
      return;
    }
    auto *f = ir::calledFunction(c);
    if (!f)
      throw Unsupported("a loop transition over an indirect call");
    if (!isa<CallInst>(c) || c.hasOperandBundles() ||
        (c.getFunctionType() != f->getFunctionType() && !f->isDeclaration()))
      rejectExtended("a loop transition over an indirect or exceptional call");
    StringRef name = f->getName();
    // A marker on a callee's static local changes the life of that local
    // only; scan() demands the capture proof of every such local.
    if (isa<LifetimeIntrinsic>(c))
      if (auto *a = dyn_cast<AllocaInst>(c.getArgOperand(0));
          a && a->isStaticAlloca() && a->getFunction() != l.getHeader()->getParent())
        return;
    if (name == "malloc" || name == "calloc" || name == "realloc" || name == "free" ||
        name == "__vereda_library_held" || name.starts_with("llvm.lifetime") ||
        name.starts_with("llvm.stacksave") || name.starts_with("llvm.stackrestore"))
      rejectExtended("a loop transition with allocation or lifetime effects");
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.paramHasAttr(i, Attribute::ByVal) || c.paramHasAttr(i, Attribute::InAlloca) ||
          c.paramHasAttr(i, Attribute::Preallocated))
        rejectExtended("a loop transition with an implicit argument allocation");
    if (!f->isDeclaration()) {
      result.directStoresOnly = false;
      calls[c.getFunction()].push_back(f);
      callSites.push_back(&c);
      if (walked.insert(f).second)
        pending.push_back(f);
      return;
    }
    if (writesNothing(name, c.arg_size())) {
      if (name == "malloc" || name == "calloc" || name == "free" ||
          name == "__vereda_uninitialised" || name == "__vereda_library_held" ||
          name.starts_with("llvm.lifetime") || name.starts_with("llvm.stacksave") ||
          name.starts_with("llvm.stackrestore"))
        result.directStoresOnly = false;
      return;
    }
    result.directStoresOnly = false;
    if (inductionExternal(c)) {
      result.externalEffects |= !c.onlyReadsMemory();
      if (!c.onlyReadsMemory())
        for (const Use &arg : c.args()) {
          if (!arg->getType()->isPointerTy() || isa<ConstantPointerNull>(arg.get()))
            continue;
          auto *g = dyn_cast<GlobalVariable>(getUnderlyingObject(arg.get()));
          // Constant byte strings contain no pointer edges to follow.
          if (g && g->isConstant() && g->hasInitializer() &&
              isa<ConstantDataSequential>(g->getInitializer()))
            continue;
          // Even a readonly argument may contain pointers the call follows.
          targets.push_back(arg.get());
        }
      return;
    }
    if (c.onlyReadsMemory()) {
      if (!f->isIntrinsic() || c.mayHaveSideEffects())
        rejectExtended("a loop transition over a call to " + name.str());
      return;
    }
    if (isa<AnyMemIntrinsic>(c) || name == "memset" || name == "memcpy" || name == "memmove" ||
        name == "__VERIFIER_nondet_memory") {
      targets.push_back(c.getArgOperand(0));
      return;
    }
    if (!f->isIntrinsic())
      throw Unsupported("a loop transition over a call to " + name.str());
    rejectExtended("a loop transition over a call to " + name.str());
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.getArgOperand(i)->getType()->isPointerTy() && !c.onlyReadsMemory(i))
        targets.push_back(c.getArgOperand(i));
  }

  // Lift formal destinations to the complete union of call-site actuals.
  // Only the loop's frame may supply SSA bindings to the walker. Acyclic
  // call graphs permit memoizing each formal without enumerating paths.
  void mapFormals() {
    DenseMap<const Function *, SmallVector<const CallBase *, 4>> callers;
    for (const CallBase *c : callSites)
      callers[ir::calledFunction(*c)].push_back(c);
    const Function *owner = l.getHeader()->getParent();
    using Roots = SmallSetVector<const Value *, 4>;
    DenseMap<const Argument *, Roots> mapped;
    struct Frame {
      const Argument *arg;
      SmallVector<const Value *, 4> dependencies;
      size_t next = 0;
      Roots roots;
    };
    auto checkActual = [&](const Value *actual) {
      bool phi = false;
      SmallPtrSet<const Value *, 16> checkedActuals;
      SmallVector<const Value *, 8> work{actual};
      while (!work.empty()) {
        const Value *v = work.pop_back_val();
        if (!checkedActuals.insert(v).second)
          continue;
        if (auto *p = dyn_cast<PointerType>(v->getType()); p && p->getAddressSpace())
          throw Unsupported("a loop transition mapping a non-default address space");
        if (auto *i = dyn_cast<Instruction>(v);
            i && i->getFunction() != owner && isa<CallBase, FreezeInst>(i))
          throw Unsupported("a loop transition mapping a foreign instruction root");
        if (auto *p = dyn_cast<PHINode>(v)) {
          phi |= p->getFunction() != owner;
          for (const Value *incoming : p->incoming_values())
            work.push_back(incoming);
        } else if (auto *g = dyn_cast<GEPOperator>(v))
          work.push_back(g->getPointerOperand());
        else if (auto *s = dyn_cast<SelectInst>(v)) {
          work.push_back(s->getTrueValue());
          work.push_back(s->getFalseValue());
        } else if (auto *c = dyn_cast<Operator>(v);
                   c && (c->getOpcode() == Instruction::BitCast ||
                         c->getOpcode() == Instruction::AddrSpaceCast))
          work.push_back(c->getOperand(0));
      }
      return phi;
    };
    auto frame = [&](const Argument *a) {
      Frame f{a};
      auto *type = dyn_cast<PointerType>(a->getType());
      if (!type || type->getAddressSpace())
        throw Unsupported("a loop transition mapping a non-default address space");
      auto found = callers.find(a->getParent());
      if (found == callers.end())
        throw Unsupported("a loop transition with an unmapped callee argument");
      for (const CallBase *call : found->second) {
        const Value *actual = ir::calledArgument(*call, *a);
        if (!actual)
          throw Unsupported("a loop transition with incompatible callee arguments");
        if (checkActual(actual)) {
          // Do not let underlying-object stripping hide a cyclic or
          // unexplained incoming address. Resolve the entire expression.
          foreignRoots.insert(actual);
          continue;
        }
        SmallVector<const Value *, 4> roots;
        getUnderlyingObjects(actual, roots);
        if (roots.empty())
          throw Unsupported("a loop transition mapping an unexplained pointer root");
        f.dependencies.append(roots);
      }
      return f;
    };
    for (const Argument *root : formals) {
      if (!mapped.contains(root)) {
        SmallVector<Frame, 8> work;
        work.push_back(frame(root));
        while (!work.empty()) {
          Frame &f = work.back();
          if (f.next == f.dependencies.size()) {
            mapped.try_emplace(f.arg, std::move(f.roots));
            work.pop_back();
            continue;
          }
          const Value *v = f.dependencies[f.next];
          auto *type = dyn_cast<PointerType>(v->getType());
          if (!type || type->getAddressSpace())
            throw Unsupported("a loop transition mapping a non-default address space");
          if (auto *a = dyn_cast<Argument>(v); a && a->getParent() != owner) {
            auto found = mapped.find(a);
            if (found == mapped.end()) {
              work.push_back(frame(a));
              continue;
            }
            f.roots.insert(found->second.begin(), found->second.end());
          } else {
            if (auto *op = dyn_cast<Operator>(v);
                op && (op->getOpcode() == Instruction::IntToPtr ||
                       (isa<LoadInst>(v) && cast<Instruction>(v)->getFunction() != owner))) {
              foreignRoots.insert(v);
            } else {
              if (auto *i = dyn_cast<Instruction>(v);
                  i && !isa<AllocaInst>(i) && i->getFunction() != owner)
                throw Unsupported("a loop transition mapping a foreign instruction root");
              f.roots.insert(v);
            }
          }
          ++f.next;
        }
      }
      for (const Value *v : mapped.find(root)->second) {
        if (auto *a = dyn_cast<AllocaInst>(v)) {
          if (a->getFunction() == owner && !l.contains(a))
            result.objects.insert(a);
          // Other allocas are private callee storage, validated before this
          // closure. They are created after the pre-state, unlike other arms.
        } else if (isa<GlobalVariable>(v))
          result.objects.insert(v);
        else
          result.pointerRoots.insert(v);
      }
    }
  }

  // Resolve foreign addresses through every call site and every phi arm.
  // Integer arithmetic requires fixed storage with every intermediate in
  // range (including one-past). Loads instead describe fixed source slots;
  // the walker proves their complete target set and stability.
  void mapForeignRoots() {
    struct Address {
      const Value *object;
      uint64_t low, high, size;
    };
    using Addresses = SmallVector<Address, 4>;
    const DataLayout &dl = l.getHeader()->getModule()->getDataLayout();
    unsigned bits = dl.getPointerSizeInBits();
    SmallPtrSet<const Value *, 16> active;
    DenseMap<const Value *, Addresses> memo;
    DenseMap<const LoadInst *, SmallVector<LoopWrites::PointerSlot, 4>> slots;
    const Value *unresolved = nullptr;
    auto refuse = [&]() -> void {
      std::string detail;
      raw_string_ostream out(detail);
      if (auto *i = dyn_cast_or_null<Instruction>(unresolved))
        out << " in " << i->getFunction()->getName() << ": " << *i;
      else if (unresolved)
        out << ": " << *unresolved;
      throw Unsupported("a loop transition writing through a foreign callee pointer" + detail);
    };
    std::function<Addresses(const Value *)> resolve = [&](const Value *v) -> Addresses {
      if (auto found = memo.find(v); found != memo.end())
        return found->second;
      if (auto *p = dyn_cast<PointerType>(v->getType()); p && p->getAddressSpace())
        refuse();
      if (!active.insert(v).second)
        refuse();
      auto cleanup = scope_exit([&] { active.erase(v); });
      Addresses out;
      if (auto *a = dyn_cast<AllocaInst>(v)) {
        auto size = a->getAllocationSize(dl);
        if (!a->isStaticAlloca() || !size || size->isScalable())
          refuse();
        if (a->getFunction() == l.getHeader()->getParent() && l.contains(a))
          refuse();
        out.push_back({a, 0, 0, size->getFixedValue()});
      } else if (auto *g = dyn_cast<GlobalVariable>(v)) {
        if (!g->getValueType()->isSized() || g->isDeclaration())
          refuse();
        TypeSize size = dl.getTypeAllocSize(g->getValueType());
        if (size.isScalable())
          refuse();
        out.push_back({g, 0, 0, size.getFixedValue()});
      } else if (auto *a = dyn_cast<Argument>(v)) {
        if (a->getParent() == l.getHeader()->getParent())
          refuse();
        for (const CallBase *call : callSites)
          if (ir::calledFunction(*call) == a->getParent()) {
            const Value *actual = ir::calledArgument(*call, *a);
            if (!actual)
              refuse();
            out.append(resolve(actual));
          }
        if (out.empty())
          refuse();
      } else if (auto *g = dyn_cast<GEPOperator>(v)) {
        APInt offset(bits, 0);
        if (g->getPointerAddressSpace() || !g->accumulateConstantOffset(dl, offset) ||
            offset.isNegative() || bits > 64)
          refuse();
        out = resolve(g->getPointerOperand());
        uint64_t delta = offset.getZExtValue();
        for (Address &a : out) {
          if (delta > a.size - a.high)
            refuse();
          a.low += delta;
          a.high += delta;
        }
      } else if (auto *load = dyn_cast<LoadInst>(v)) {
        if (!load->isSimple() || !load->getType()->isPointerTy() ||
            load->getPointerAddressSpace())
          refuse();
        // A saved SSA load may predate a change to its source slot. Only
        // loads executed by this iteration can use a header-slot snapshot;
        // earlier loads require their original binding, not another read.
        if (load->getFunction() == l.getHeader()->getParent() && !l.contains(load))
          refuse();
        if (load->getFunction() != l.getHeader()->getParent()) {
          auto fields = globalPointerSlots(merges, *load, callSites);
          if (!fields.empty()) {
            for (auto [object, offset] : fields)
              slots[load].push_back({object, offset, load});
            out.push_back({load, 0, 0, 0});
            memo.try_emplace(v, out);
            return out;
          }
        }
        auto locations = resolve(load->getPointerOperand());
        SmallVector<LoopWrites::PointerSlot, 4> mapped;
        for (const Address &a : locations) {
          // Only fixed storage exists in the header frame. A loaded slot
          // address would need a separate transitive link-stability proof.
          auto *local = dyn_cast<AllocaInst>(a.object);
          if ((!isa<GlobalVariable>(a.object) &&
               !(local && local->getFunction() == l.getHeader()->getParent())) ||
              a.low != a.high || bits / 8 > a.size - a.high)
            refuse();
          mapped.push_back({a.object, a.low, load});
        }
        slots.try_emplace(load, std::move(mapped));
        // Zero size is a marker for a runtime target, not a byte bound.
        // Only its complete object closure is established by the walker.
        out.push_back({load, 0, 0, 0});
      } else if (auto *phi = dyn_cast<PHINode>(v)) {
        for (const Value *incoming : phi->incoming_values())
          out.append(resolve(incoming));
        if (out.empty())
          refuse();
      } else if (auto *s = dyn_cast<SelectInst>(v)) {
        out = resolve(s->getTrueValue());
        out.append(resolve(s->getFalseValue()));
      } else if (auto *op = dyn_cast<Operator>(v)) {
        unsigned code = op->getOpcode();
        if (code == Instruction::PtrToInt || code == Instruction::IntToPtr) {
          Type *integer = code == Instruction::PtrToInt ? v->getType()
                                                       : op->getOperand(0)->getType();
          Type *pointer = code == Instruction::PtrToInt ? op->getOperand(0)->getType()
                                                       : v->getType();
          if (!integer->isIntegerTy(bits) || bits > 64 ||
              pointer->getPointerAddressSpace())
            refuse();
          out = resolve(op->getOperand(0));
          // A loaded pointer's object closure does not establish that its
          // offset is in range. An integer conversion could reassign an
          // out-of-range numeric address to a different object, even at +0.
          if (code == Instruction::PtrToInt && llvm::any_of(out, [](const Address &a) {
                return isa<LoadInst>(a.object);
              }))
            refuse();
        } else if (code == Instruction::Add || code == Instruction::Sub) {
          if (!v->getType()->isIntegerTy(bits) || bits > 64)
            refuse();
          const Value *base = op->getOperand(0), *delta = op->getOperand(1);
          try {
            out = resolve(base);
          } catch (const Unsupported &) {
            if (code != Instruction::Add)
              throw;
            // Addition is commutative. LLVM can move a bounded index to
            // the left of the address; both orientations need the same proof.
            std::swap(base, delta);
            out = resolve(base);
          }
          KnownBits known = computeKnownBits(delta, dl, nullptr, nullptr, nullptr,
                                            /*UseInstrInfo=*/false);
          if (known.hasConflict())
            refuse();
          uint64_t low = known.getMinValue().getZExtValue();
          uint64_t high = known.getMaxValue().getZExtValue();
          if (low > high)
            refuse();
          for (Address &a : out) {
            if (code == Instruction::Add) {
              if (high > a.size - a.high)
                refuse();
              a.low += low;
              a.high += high;
            } else {
              if (high > a.low)
                refuse();
              a.low -= high;
              a.high -= low;
            }
          }
        } else if (code == Instruction::BitCast && v->getType()->isPointerTy()) {
          out = resolve(op->getOperand(0));
        } else {
          refuse();
        }
      } else {
        refuse();
      }
      memo.try_emplace(v, out);
      return out;
    };
    for (const Value *v : foreignRoots) {
      unresolved = v;
      for (const Address &a : resolve(v)) {
        if (auto *load = dyn_cast<LoadInst>(a.object)) {
          result.pointerSlots.append(slots.find(load)->second);
          continue;
        }
        auto *local = dyn_cast<AllocaInst>(a.object);
        if (!local || local->getFunction() == l.getHeader()->getParent())
          result.objects.insert(a.object);
        // Private callee objects do not exist in the header pre-state.
      }
    }
  }

  void rejectRecursion() {
    DenseMap<const Function *, unsigned> colour;
    for (const auto &entry : calls) {
      if (colour.lookup(entry.first))
        continue;
      SmallVector<std::pair<const Function *, size_t>, 8> work{{entry.first, 0}};
      colour[entry.first] = 1;
      while (!work.empty()) {
        auto &[f, next] = work.back();
        auto found = calls.find(f);
        if (found == calls.end() || next == found->second.size()) {
          colour[f] = 2;
          work.pop_back();
          continue;
        }
        const Function *callee = found->second[next++];
        if (colour.lookup(callee) == 1)
          throw Unsupported("a loop transition through recursive calls");
        if (!colour.lookup(callee)) {
          colour[callee] = 1;
          work.push_back({callee, 0});
        }
      }
    }
  }
};

LoopWrites scan(const Loop &l) {
  Writes w(l);
  for (const BasicBlock *bb : l.blocks())
    for (const Instruction &inst : *bb)
      w.instruction(inst);
  while (!w.pending.empty()) {
    const Function *f = w.pending.pop_back_val();
    for (const Instruction &inst : instructions(*f))
      w.instruction(inst, true);
  }
  if (w.result.asmEffects || w.result.externalEffects || w.result.usesMappedRoots ||
      !w.result.pointerRoots.empty() || !w.result.pointerSlots.empty()) {
    if (!w.extendedError.empty())
      throw Unsupported(w.extendedError);
    w.rejectRecursion();
    // A private callee local is born after the pre-state and expires on
    // return. Only extended loops need this capture proof; known-only loops
    // keep their existing local handling without extra capture queries.
    for (const AllocaInst *a : w.calleeLocals)
      if (!framePrivateLocal(a))
        throw Unsupported("a loop transition with an allocation in its body");
    if (w.result.usesMappedRoots) {
      w.mapFormals();
      w.mapForeignRoots();
    }
  }
  return std::move(w.result);
}

} // namespace

LoopWrites loopWrites(const Loop &l) {
  return scan(l);
}

// The library calls that return a fresh heap object.
static bool allocator(const Function &f) {
  return ir::hasLibrarySemantics(f) &&
         is_contained<StringRef>({"malloc", "calloc", "realloc", "strdup", "strndup",
                                  "aligned_alloc", "valloc"}, ir::libraryName(f));
}

// Keep the closure of a step identical for havoc and exact snapshots.
// Collect every call site even when a function body was already visited.
template <class Visit>
static void scanHeader(const Loop &loop, Callers &callers, Visit visit) {
  SmallVector<const Function *, 8> pending;
  auto scan = [&](const Instruction &i) {
    if (auto *c = dyn_cast<CallBase>(&i))
      if (auto *f = ir::calledFunction(*c); f && !f->isDeclaration()) {
        // Visit the public allocation call as well as its model body:
        // PointsTo names the call, not the malloc inside the model.
        if (allocator(*f))
          visit(i);
        auto &sites = callers[f];
        if (sites.empty())
          pending.push_back(f);
        sites.push_back(c);
        return;
      }
    visit(i);
  };
  for (const BasicBlock *block : loop.blocks())
    for (const Instruction &i : *block)
      scan(i);
  while (!pending.empty())
    for (const Instruction &i : instructions(pending.pop_back_val()))
      scan(i);
}

SmallVector<const Instruction *, 8> headerAccesses(const Loop &loop) {
  SmallVector<const Instruction *, 8> accesses;
  Callers callers;
  scanHeader(loop, callers, [&](const Instruction &i) {
    if (isa<LoadInst, StoreInst>(i))
      accesses.push_back(&i);
  });
  return accesses;
}

// Clang can emit separate GEPs and index extensions for the two sides
// of b[i] = b[i]. Require identical bases, element types and indices.
// Compare SSA operands, never two independent loads of the index.
static bool sameByte(const Value *a, const Value *b) {
  if (a == b)
    return !isa<UndefValue>(a);
  auto *x = dyn_cast<GetElementPtrInst>(a);
  auto *y = dyn_cast<GetElementPtrInst>(b);
  if (!x || !y || x->getSourceElementType() != y->getSourceElementType() ||
      x->getPointerOperand() != y->getPointerOperand() ||
      isa<UndefValue>(x->getPointerOperand()) || x->getNumIndices() != y->getNumIndices())
    return false;
  for (auto &&[i, j] : zip(x->indices(), y->indices())) {
    if (i.get() == j.get() && !isa<UndefValue>(i))
      continue;
    auto *left = dyn_cast<CastInst>(i), *right = dyn_cast<CastInst>(j);
    if (!left || !right || !isa<ZExtInst, SExtInst>(left) ||
        isa<UndefValue>(left->getOperand(0)) || !left->isIdenticalTo(right))
      return false;
  }
  return true;
}

bool selfByteCopy(const StoreInst &store) {
  auto *load = dyn_cast<LoadInst>(store.getValueOperand());
  if (!load || !load->getType()->isIntegerTy(8) || !load->hasOneUse() ||
      !load->isSimple() || !store.isSimple() || load->getParent() != store.getParent() ||
      !sameByte(load->getPointerOperand(), store.getPointerOperand()))
    return false;
  for (auto *i = load->getNextNode(); i != &store; i = i->getNextNode()) {
    if (auto *call = dyn_cast<CallBase>(i)) {
      auto *f = ir::calledFunction(*call);
      if (!f || !f->isDeclaration() ||
          (f->getName() != "__vereda_check_deref" && f->getName() != "__vereda_check_offset"))
        return false;
    } else if (i->mayWriteToMemory())
      return false;
  }
  return true;
}

// Follow the call graph once. Resolve destinations only after the scan:
// a formal may have further actuals at a later call site. Losing a base
// (an integer round trip, loaded pointer, opaque call, ...) widens to all
// storage, never to just the object that happened to be selected at entry.
HeaderWrites headerWrites(const Loop &loop) {
  return headerWritesWithPointsTo(loop, nullptr);
}

HeaderWrites headerWritesWithPointsTo(const Loop &loop, const PointsTo *pt) {
  HeaderWrites writes;
  const Function *owner = loop.getHeader()->getParent();
  SmallVector<const Value *, 8> roots;
  Callers callers;
  SmallVector<const StoreInst *, 8> stores;
  SmallSetVector<const Value *, 4> arguments;
  auto scan = [&](const Instruction &i) {
    if (auto *a = dyn_cast<AllocaInst>(&i)) {
      if (a->getFunction() != owner && !framePrivateLocal(a))
        writes.stackSites.insert(a);
    } else if (auto *s = dyn_cast<StoreInst>(&i)) {
      if (selfByteCopy(*s))
        return;
      stores.push_back(s);
      // Scalar stores still need a provenance proof after collecting all
      // callers. A float bitcast from pointer bits can carry an edge too.
      Type *type = s->getValueOperand()->getType();
      writes.addsEdges |=
          !type->isIntegerTy() && !type->isFloatingPointTy() && !type->isPointerTy();
    } else if (auto *r = dyn_cast<AtomicRMWInst>(&i)) {
      roots.push_back(r->getPointerOperand());
      writes.addsEdges = true;
    } else if (auto *x = dyn_cast<AtomicCmpXchgInst>(&i)) {
      roots.push_back(x->getPointerOperand());
      writes.addsEdges = true;
    } else if (auto *m = dyn_cast<AnyMemIntrinsic>(&i)) {
      roots.push_back(m->getRawDest());
      writes.addsEdges = true;
    } else if (auto *c = dyn_cast<CallBase>(&i)) {
      if (c->isInlineAsm()) {
        if (!ir::registerOnlyAsm(*c))
          writes.changesLocale = writes.external = writes.unknown = true;
        return;
      }
      const Function *f = ir::calledFunction(*c);
      if (!f)
        throw Unsupported("an unresolved induction callee");
      StringRef n = f->getName();
      auto pointer = [&](unsigned a) {
        return a < c->arg_size() && c->getArgOperand(a)->getType()->isPointerTy();
      };
      if (allocator(*f)) {
        n = ir::libraryName(*f);
        unsigned args = is_contained<StringRef>({"malloc", "strdup", "valloc"}, n) ? 1 : 2;
        if (!c->getType()->isPointerTy() || c->arg_size() != args ||
            (n == "realloc" && !pointer(0)))
          throw Unsupported("malformed allocation call in induction");
        writes.sites.insert(c);
        // Usually the linked realloc body provides malloc, memcpy and
        // free directly. Cover an unexpanded declaration as well.
        if (n == "realloc" && f->isDeclaration()) {
          writes.releaseSites.insert(c);
          writes.unknown = true;
        }
      } else if (n == "free") {
        if (c->arg_size() != 1 || !pointer(0))
          throw Unsupported("malformed free call in induction");
        writes.releaseSites.insert(c);
      } else if (n == "__VERIFIER_nondet_memory" || n == "__vereda_input_memory" ||
                 n == "__vereda_havoc" || n == "memcpy" || n == "memset" || n == "memmove") {
        writes.addsEdges = true;
        if (!pointer(0) || c->arg_size() < (n.starts_with("mem") ? 3u : 1u))
          writes.unknown = true;
        else
          roots.push_back(c->getArgOperand(0));
      } else if ((!writesNothing(n, c->arg_size()) ||
                  (n.starts_with("__vereda_check_") &&
                   !is_contained<StringRef>({"__vereda_check_call", "__vereda_check_alignment",
                       "__vereda_check_nonnull", "__vereda_check_divisor",
                       "__vereda_check_count_zero", "__vereda_check_float_cast_overflow",
                       "__vereda_check_same_object", "__vereda_check_memory_extent",
                       "__vereda_check_offset", "__vereda_check_access", "__vereda_check_deref",
                       "__vereda_check_free"}, n))) &&
                 n != "llvm.trap" && !(f->isIntrinsic() && c->onlyReadsMemory())) {
        // Bodyless model effects, such as formatted conversion stores,
        // need not be covered by the generic readonly call handling.
        writes.external = true;
        writes.changesLocale |=
            !f->isIntrinsic() && !c->hasFnAttr("vereda.preserves_locale");
        // The fallback for a lowered indirect call uses exactly the
        // ordinary argument, external storage and errno effects. A
        // library model may also write through implicit arguments.
        StringRef suffix = n;
        bool fallback = suffix.consume_front("__vereda_unknown_target") &&
                        (suffix.empty() || (suffix.consume_front(".") && !suffix.empty() &&
                                            suffix.find_first_not_of("0123456789") == StringRef::npos));
        if (auto *roots = c->getMetadata("vereda.write.roots")) {
          for (const MDOperand &root : roots->operands())
            arguments.insert(cast<ValueAsMetadata>(root.get())->getValue());
        } else if (!fallback)
          writes.implicitWrites = true;
        for (unsigned a = 0; a < c->arg_size(); ++a)
          if (pointer(a))
            arguments.insert(c->getArgOperand(a));
      }
    } else if (!isa<LoadInst>(i) && i.mayWriteToMemory())
      writes.unknown = true;
  };
  scanHeader(loop, callers, scan);

  // Resolve both reads and writes through every call site. A second
  // offset for the same formal may be a recursive shift. In that case
  // fall back to whole objects instead of choosing one address.
  const auto &dl = owner->getDataLayout();
  auto resolve = [&](const Value *address, auto visit, bool bindOwner = false) {
    SmallVector<std::pair<const Value *, uint64_t>, 4> work{{address, 0}};
    DenseMap<const Argument *, uint64_t> offsets;
    bool found = false;
    while (!work.empty()) {
      auto [v, delta] = work.pop_back_val();
      if (!v || !v->getType()->isPointerTy() || v->getType()->getPointerAddressSpace())
        return false;
      int64_t off;
      const Value *base = GetPointerBaseWithConstantOffset(v, off, dl);
      if (off < 0 || uint64_t(off) > UINT64_MAX - delta || base->getType()->getPointerAddressSpace())
        return false;
      delta += off;
      if (auto *arg = dyn_cast<Argument>(base); arg && (!bindOwner || arg->getParent() != owner)) {
        auto [it, first] = offsets.try_emplace(arg, delta);
        if (it->second != delta || arg->getParent() == owner || arg->hasByValAttr())
          return false;
        if (!first)
          continue;
        auto sites = callers.find(arg->getParent());
        if (sites == callers.end())
          return false;
        for (const auto *site : sites->second) {
          if (site->paramHasAttr(arg->getArgNo(), Attribute::ByVal))
            return false;
          work.push_back({ir::calledArgument(*site, *arg), delta});
        }
        continue;
      }
      if (!visit(base, delta))
        return false;
      found = true;
    }
    return found;
  };
  // Wait until all call sites are known. A wrapper can pass different
  // objects to the same callback, including on earlier iterations.
  // Walk backwards from a call to its saved header values. Reuse
  // shared suffixes of a path. A cycle adding another dereference
  // or shifting a slot cannot be described by a fixed sequence.
  for (const Value *arg : arguments) {
    using Path = HeaderWrites::ArgumentPath;
    SmallVector<Path, 4> work{{arg, {}}};
    DenseMap<const Value *, SmallVector<uint64_t, 2>> seen;
    auto before = writes.arguments.size();
    while (!work.empty() && !writes.unknown) {
      auto [v, path] = work.pop_back_val();
      auto [it, first] = seen.try_emplace(v, path);
      if (!first) {
        writes.unknown = it->second != path;
        continue;
      }
      writes.unknown = !resolve(v, [&](const Value *base, uint64_t off) {
        auto offsets = path;
        // The final argument's object is enough for the callback
        // closure. Every intermediate slot needs an exact address.
        if (!offsets.empty()) {
          if (off > UINT64_MAX - offsets.back())
            return false;
          offsets.back() += off;
        }
        auto *i = dyn_cast<Instruction>(base);
        if (!i || (i->getFunction() == owner && !loop.contains(i))) {
          writes.arguments.push_back({base, std::move(offsets)});
        } else if (auto *phi = dyn_cast<PHINode>(i)) {
          for (const Value *incoming : phi->incoming_values())
            work.push_back({incoming, offsets});
        } else if (auto *select = dyn_cast<SelectInst>(i)) {
          work.push_back({select->getTrueValue(), offsets});
          work.push_back({select->getFalseValue(), offsets});
        } else if (auto *load = dyn_cast<LoadInst>(i);
                   load && load->isSimple() && !load->getPointerAddressSpace()) {
          offsets.push_back(0);
          work.push_back({load->getPointerOperand(), std::move(offsets)});
        } else
          return false;
        return true;
      }, true);
    }
    if (writes.arguments.size() == before)
      writes.unknown = true;
  }
  auto invariant = [&](const Value *base) {
    auto *i = dyn_cast<Instruction>(base);
    return i && !isa<AllocaInst>(i) && i->getFunction() == owner && !loop.contains(i);
  };
  // Follow all normal returns of an ordinary call. The walker can
  // substitute a library operation for some definitions without debug
  // records, so their IR returns are not authoritative.
  auto returns = [](const CallBase &call, SmallVectorImpl<const Value *> &out) {
    auto *f = call.getCalledFunction();
    if (!f || f->isDeclaration() || call.hasOperandBundles() ||
        (f->getMetadata("vereda.linked.model") &&
         ir::stringOperation(f->getName()) != ir::StringOperation::None))
      return false;
    size_t before = out.size();
    for (const auto &bb : *f)
      if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
        out.push_back(ret->getReturnValue());
    return out.size() != before;
  };
  // Every alternative must be the direct result of a new allocation
  // in this iteration, possibly forwarded through a wrapper.
  auto allocation = [&](const Value *value, SmallVectorImpl<const CallBase *> &origins) {
    if (writes.sites.empty())
      return false;
    SmallVector<const Value *, 4> work{value};
    SmallPtrSet<const Value *, 8> seen;
    while (!work.empty()) {
      auto *i = dyn_cast<Instruction>(work.pop_back_val());
      // The same wrapper may have run before this loop. Its earlier
      // result denotes a concrete object rather than a new generation.
      if (!i || (i->getFunction() == owner && !loop.contains(i)))
        return false;
      if (!seen.insert(i).second)
        continue;
      // A common return block can merge several allocation sites.
      if (auto *phi = dyn_cast<PHINode>(i)) {
        for (const Value *incoming : phi->incoming_values())
          work.push_back(incoming);
        continue;
      }
      if (auto *select = dyn_cast<SelectInst>(i)) {
        work.append({select->getTrueValue(), select->getFalseValue()});
        continue;
      }
      auto *c = dyn_cast<CallBase>(i);
      if (!c)
        return false;
      if (writes.sites.contains(c))
        origins.push_back(c);
      else if (!returns(*c, work))
        return false;
    }
    return !origins.empty();
  };
  for (auto *store : stores) {
    SmallVector<const CallBase *, 2> origins;
    auto *dest = store->getPointerOperand();
    auto *ty = store->getValueOperand()->getType();
    // A pointer value written to an entire slot has two possible
    // effects: the slot itself can change, and a subsequent store
    // through it can reach the new target. Keep both for the walker.
    if (store->isSimple() && ty->isPointerTy() && !ty->getPointerAddressSpace() &&
        !store->getPointerAddressSpace() &&
        (isa<GlobalVariable, ConstantPointerNull>(store->getValueOperand()) ||
         allocation(store->getValueOperand(), origins))) {
      // A helper can assign the same pointer through several actual
      // slots. Keep the complete set or fall back to ordinary roots.
      auto before = writes.assignments.size();
      if (resolve(dest, [&](const Value *base, uint64_t offset) {
            auto *g = dyn_cast<GlobalVariable>(base);
            if (!g || g->isDeclaration() || g->isConstant() || !g->getValueType()->isSized())
              return false;
            auto size = dl.getTypeAllocSize(g->getValueType());
            if (size.isScalable() || offset > size.getFixedValue() ||
                dl.getPointerSize() > size.getFixedValue() - offset)
              return false;
            writes.assignments.push_back({g, offset, store->getValueOperand(), origins});
            return true;
          }))
        continue;
      writes.assignments.resize(before);
    }
    // Whole-slot assignments above have an explicit last-writer set.
    // Every other store must be unable to introduce a pointer edge.
    if (writes.external && !writes.addsEdges)
      writes.addsEdges = ty->isPointerTy() || storedProvenance(store->getValueOperand(), owner, callers);
    auto before = writes.ranges.size();
    if (store->isSimple() && ty->isIntegerTy() &&
        resolve(dest, [&](const Value *base, uint64_t delta) {
          if (!invariant(base))
            return false;
          writes.ranges.push_back({base, delta, dl.getTypeStoreSize(ty).getFixedValue()});
          return true;
        }))
      continue;
    writes.ranges.resize(before);
    roots.push_back(dest);
  }
  SlotMerges merges;
  auto slots = [&](const LoadInst *load) {
    SmallVector<std::pair<const Value *, uint64_t>, 4> fields;
    if (load->getFunction() == owner)
      fields = globalPointerSlots(merges, *load);
    else if (auto it = callers.find(load->getFunction()); it != callers.end())
      fields = globalPointerSlots(merges, *load, it->second);
    if (!fields.empty()) {
      for (auto [object, offset] : fields)
        writes.slots.push_back({object, offset, load});
      return true;
    }
    return resolve(load->getPointerOperand(), [&](const Value *base, uint64_t delta) {
      std::optional<TypeSize> size;
      if (auto *g = dyn_cast<GlobalVariable>(base);
          g && !g->isDeclaration() && g->getValueType()->isSized())
        size = dl.getTypeAllocSize(g->getValueType());
      else if (auto *a = dyn_cast<AllocaInst>(base); a && a->isStaticAlloca())
        size = a->getAllocationSize(dl);
      if (!invariant(base) && (!size || size->isScalable() || delta > size->getFixedValue() ||
                               dl.getPointerSize() > size->getFixedValue() - delta))
        return false;
      writes.slots.push_back({base, delta, load});
      return true;
    });
  };
  // A static alloca identity may name a live ancestor frame. Only
  // descendants that cannot call the owner are absent from the pre-state.
  DenseMap<const Function *, bool> reaches;
  auto reachesOwner = [&](const Function *start) {
    if (auto it = reaches.find(start); it != reaches.end())
      return it->second;
    SmallVector<const Function *, 8> pending{start};
    SmallPtrSet<const Function *, 16> seenFunctions;
    while (!pending.empty()) {
      const Function *f = pending.pop_back_val();
      if (!seenFunctions.insert(f).second)
        continue;
      for (const Instruction &i : instructions(f))
        if (auto *call = dyn_cast<CallBase>(&i)) {
          const Function *next = ir::calledFunction(*call);
          if (!next || next == owner || reaches.lookup(next))
            return reaches[start] = true;
          if (!next->isDeclaration() && !reaches.contains(next))
            pending.push_back(next);
        }
    }
    // A complete negative traversal proves every visited function safe,
    // even in a cycle. A positive traversal proves only its own root.
    for (auto *f : seenFunctions)
      reaches[f] = false;
    return false;
  };
  const bool recursiveOwner = reachesOwner(owner);
  auto absentFrame = [&](const AllocaInst *a) {
    return a->getFunction() != owner && callers.count(a->getFunction()) &&
           !reachesOwner(a->getFunction());
  };
  auto resolveWithPointsTo = [&](const Value *v) -> bool {
    if (!pt || !pt->valid() || !v->getType()->isPointerTy())
      return false;
    auto r = pt->targets(v);
    if (!r.complete)
      return false;
    for (const Value *obj : r.objects) {
      if (isa<Function>(obj))
        continue;
      if (isa<GlobalVariable>(obj)) {
        writes.roots.insert(obj);
        continue;
      }
      if (auto *a = dyn_cast<AllocaInst>(obj)) {
        if (absentFrame(a))
          continue;
        if (a->getFunction() != owner || recursiveOwner)
          return false;
        if (!loop.contains(a)) {
          writes.roots.insert(a);
          continue;
        }
        return false;
      }
      if (auto *call = dyn_cast<CallBase>(obj)) {
        if (writes.sites.contains(call)) {
          writes.modifiedSites.insert(call);
          continue;
        }
        if (call->getFunction() == owner && !loop.contains(call)) {
          writes.roots.insert(call);
          continue;
        }
        return false;
      }
      return false;
    }
    return true;
  };
  SmallPtrSet<const Value *, 16> seen;
  while (!roots.empty() && !writes.unknown) {
    const Value *v = getUnderlyingObject(roots.pop_back_val());
    if (!seen.insert(v).second)
      continue;
    if (auto *arg = dyn_cast<Argument>(v); arg && arg->getParent() != owner) {
      auto it = callers.find(arg->getParent());
      if (it == callers.end())
        writes.unknown = !resolveWithPointsTo(v);
      else
        for (const CallBase *site : it->second) {
          if (const Value *actual = ir::calledArgument(*site, *arg))
            roots.push_back(actual);
          else
            writes.unknown = !resolveWithPointsTo(v);
        }
    } else if (auto *a = dyn_cast<AllocaInst>(v); a && a->getFunction() != owner) {
      writes.unknown = !absentFrame(a);
      continue;
    } else if (auto *i = dyn_cast<Instruction>(v);
               i && (i->getFunction() != owner || loop.contains(i))) {
      if (auto *phi = dyn_cast<PHINode>(i))
        for (const Value *incoming : phi->incoming_values())
          roots.push_back(incoming);
      else if (auto *select = dyn_cast<SelectInst>(i))
        roots.append({select->getTrueValue(), select->getFalseValue()});
      else if (auto *load = dyn_cast<LoadInst>(i);
               load && load->isSimple() && !load->getPointerAddressSpace())
        writes.unknown = !slots(load) && !resolveWithPointsTo(v);
      else if (auto *call = dyn_cast<CallBase>(i); call && writes.sites.contains(call))
        writes.modifiedSites.insert(call);
      else if (auto *call = dyn_cast<CallBase>(i))
        writes.unknown = !returns(*call, roots) && !resolveWithPointsTo(v);
      else
        writes.unknown = !resolveWithPointsTo(v);
    } else if (isa<AllocaInst>(v) && recursiveOwner)
      writes.unknown = true;
    else if (isa<Instruction, Argument, GlobalVariable>(v))
      writes.roots.insert(v);
    else
      writes.unknown = !resolveWithPointsTo(v);
  }
  return writes;
}

} // namespace vereda::analysis
