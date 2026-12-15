#include "analysis/writes.h"
#include "analysis/global_pointer_slots.h"
#include "ir/callee.h"
#include "util/assert.h"
#include "util/unsupported.h"

#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/ScopeExit.h>
#include <llvm/ADT/StringExtras.h>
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

// A full-width address plus an offset that cannot leave its stack object.
// Bound every intermediate offset too; never infer provenance from a use alone.
std::optional<LocalInteger> localInteger(const Value *v, unsigned depth = 0) {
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
    auto *a = dyn_cast<AllocaInst>(root);
    if (!a || !a->isStaticAlloca() || a->getFunction() != i->getFunction() ||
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
  auto base = localInteger(i->getOperand(0), depth + 1);
  const Value *delta = i->getOperand(1);
  if (!base && (i->getOpcode() == Instruction::Add || i->getOpcode() == Instruction::Or)) {
    base = localInteger(i->getOperand(1), depth + 1);
    delta = i->getOperand(0);
  }
  if (!base)
    return std::nullopt;
  KnownBits known = computeKnownBits(delta, dl, nullptr, nullptr, nullptr,
                                    /*UseInstrInfo=*/false);
  uint64_t low = known.getMinValue().getZExtValue();
  uint64_t high = known.getMaxValue().getZExtValue();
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

} // namespace

const AllocaInst *frameLocalAddress(const Value *v) {
  auto *cast = dyn_cast<IntToPtrInst>(v);
  if (!cast || cast->getAddressSpace())
    return nullptr;
  auto local = localInteger(cast->getOperand(0));
  return local && local->object->getFunction() == cast->getFunction()
             ? local->object : nullptr;
}

// A pointer stored here cannot be observed: no byte of the container is
// read, and neither its pointer nor an integer address leaves this frame.
// This also covers CIL's bounded integer addresses of fields. Merely proving
// the container noncaptured would not suffice: a load could export its bytes.
static bool unreadLocal(const Value *slot, const Function *owner) {
  APInt offset(owner->getDataLayout().getPointerSizeInBits(), 0);
  const Value *root = slot->stripAndAccumulateConstantOffsets(
      owner->getDataLayout(), offset, true);
  auto *a = dyn_cast<AllocaInst>(root);
  if (!a)
    a = frameLocalAddress(root);
  if (!a || !a->isStaticAlloca() || a->getFunction() != owner)
    return false;
  SmallVector<const Value *, 8> work{a};
  SmallPtrSet<const Value *, 32> seen;
  while (!work.empty()) {
    const Value *v = work.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    for (const Use &use : v->uses()) {
      auto *i = dyn_cast<Instruction>(use.getUser());
      if (!i || i->getFunction() != owner)
        return false;
      if (isa<GetElementPtrInst, BitCastInst>(i)) {
        work.push_back(i);
      } else if (isa<PtrToIntInst>(i) || i->getOpcode() == Instruction::Add ||
                 i->getOpcode() == Instruction::Sub || i->getOpcode() == Instruction::Or) {
        auto local = localInteger(i);
        if (!local || local->object != a)
          return false;
        work.push_back(i);
      } else if (isa<IntToPtrInst>(i)) {
        if (frameLocalAddress(i) != a)
          return false;
        work.push_back(i);
      } else if (auto *store = dyn_cast<StoreInst>(i)) {
        if (&use != &store->getOperandUse(1))
          return false;
      } else if (auto *call = dyn_cast<CallBase>(i)) {
        if (isa<LifetimeIntrinsic>(call))
          continue;
        if (!call->isArgOperand(&use))
          return false;
        unsigned arg = call->getArgOperandNo(&use);
        if (!call->doesNotCapture(arg) || !call->doesNotAccessMemory(arg))
          return false;
      } else {
        return false;
      }
    }
  }
  return true;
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
  return !tracker.escaped;
}

bool printfWrites(const CallBase &c, SmallVectorImpl<const Value *> &targets) {
  auto *f = ir::calledFunction(c);
  StringRef format;
  if (!f || !f->isDeclaration() || f->getName() != "printf" ||
      !c.getFunctionType()->isVarArg() || c.getFunctionType()->getNumParams() != 1 ||
      c.arg_empty() || !getConstantStringInfo(c.getArgOperand(0), format) ||
      format.contains('$'))
    return false;
  unsigned arg = 1;
  // Match printed's argument consumption, including stars and glibc's %m.
  for (size_t i = 0; i < format.size() && arg < c.arg_size(); ++i) {
    if (format[i] != '%' || i + 1 == format.size() || format[++i] == '%')
      continue;
    for (; i < format.size() && StringRef("-+ #0'").contains(format[i]); ++i)
      ;
    if (i < format.size() && format[i] == '*') {
      ++arg;
      ++i;
    }
    for (; i < format.size() && isDigit(format[i]); ++i)
      ;
    if (i < format.size() && format[i] == '.') {
      ++i;
      if (i < format.size() && format[i] == '*') {
        ++arg;
        ++i;
      } else {
        for (; i < format.size() && isDigit(format[i]); ++i)
          ;
      }
    }
    for (; i < format.size() && StringRef("hljztLq").contains(format[i]); ++i)
      ;
    if (i == format.size() || arg >= c.arg_size())
      break;
    // An unrecognized directive could consume a different number of
    // arguments and hide a later %n from printed's parser.
    if (!StringRef("diouxXfFeEgGaAcspnmCS").contains(format[i]))
      return false;
    if (format[i] == 'm')
      continue;
    const Value *a = c.getArgOperand(arg++);
    if (format[i] == 'n' && a->getType()->isPointerTy())
      targets.push_back(a);
  }
  return true;
}

bool scanfWrites(const CallBase &c, SmallVectorImpl<const Value *> &targets,
                 SmallVectorImpl<const Value *> &strings) {
  auto *f = dyn_cast<Function>(c.getCalledOperand()->stripPointerCasts());
  if (!f || !f->isDeclaration())
    return false;
  StringRef name = f->getName();
  name.consume_front("__isoc99_");
  name.consume_front("__isoc23_");
  unsigned params = name == "scanf" ? 1 : name == "fscanf" || name == "sscanf" ? 2 : 0;
  StringRef format;
  if (!params || !c.getFunctionType()->isVarArg() ||
      c.getFunctionType()->getNumParams() != params || c.arg_size() < params ||
      !getConstantStringInfo(c.getArgOperand(params - 1), format) || format.contains('$'))
    return false;
  unsigned arg = params;
  for (size_t i = 0; i < format.size(); ++i) {
    if (format[i] != '%')
      continue;
    if (++i == format.size())
      return false;
    if (format[i] == '%')
      continue;
    bool suppressed = format[i] == '*';
    i += suppressed;
    for (; i < format.size() && isDigit(format[i]); ++i)
      ;
    for (; i < format.size() && StringRef("hljztLq").contains(format[i]); ++i)
      ;
    if (i == format.size() || !StringRef("diouxXnaAeEfFgGcCsS[").contains(format[i]))
      return false;
    char conv = format[i];
    if (conv == '[') {
      size_t start = i + 1;
      if (start < format.size() && format[start] == '^')
        ++start;
      if (start < format.size() && format[start] == ']')
        ++start;
      i = format.find(']', start);
      if (i == StringRef::npos)
        return false;
    }
    if (suppressed)
      continue;
    if (arg == c.arg_size() || !c.getArgOperand(arg)->getType()->isPointerTy())
      return false;
    (conv == 's' || conv == 'S' || conv == '[' ? strings : targets)
        .push_back(c.getArgOperand(arg++));
  }
  // Match the bodyless summary's writable fixed pointer arguments too.
  for (unsigned i = 0; i < params; ++i) {
    const Value *a = c.getArgOperand(i);
    auto *g = dyn_cast<GlobalVariable>(a->stripPointerCasts());
    if (a->getType()->isPointerTy() && !c.onlyReadsMemory(i) && !(g && g->isConstant()))
      targets.push_back(a);
  }
  return true;
}

namespace {

// The bodyless functions the walker models as writing no memory the loop
// had before: checks, assumptions, nondet values, allocation, and the
// intrinsics it ignores.
bool writesNothing(StringRef name, unsigned args) {
  return (name.starts_with("__VERIFIER_nondet_") && name != "__VERIFIER_nondet_memory") ||
         name == "__VERIFIER_assume" || name == "__VERIFIER_assert" ||
         (name == "assert" && args == 1) || name == "reach_error" ||
         name == "__VERIFIER_error" || name == "__vereda_error_label" || isAssertFail(name, args) ||
         name == "abort" || name == "exit" || name == "_Exit" || name == "malloc" ||
         name == "calloc" ||
         name == "free" || name.starts_with("__vereda_check_") ||
         name == "__vereda_uninitialised" || name == "__vereda_object_size" ||
         name == "__vereda_library_held" ||
         // The walker turns this trap into a check, with no memory write.
         name == "llvm.ubsantrap" ||
         // The failing branch carries the nonnull test. The walker reports
         // it without reading the diagnostic descriptor or changing memory.
         name == "__ubsan_handle_nonnull_arg" ||
         name == "__ubsan_handle_divrem_overflow_abort" ||
         name == "__ubsan_handle_invalid_builtin_abort" ||
         name == "__ubsan_handle_float_cast_overflow_abort" || name.starts_with("llvm.lifetime") ||
         name.starts_with("llvm.stacksave") || name.starts_with("llvm.stackrestore");
}

bool copiedInitialisation(const Value *root) {
  SmallVector<const Value *, 8> work{root};
  SmallPtrSet<const Value *, 16> seen;
  while (!work.empty()) {
    const Value *v = work.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    if (isa<LoadInst, Argument, CallBase>(v))
      return true;
    if (isa<PHINode, SelectInst, CastInst, FreezeInst>(v))
      for (const Value *op : cast<Instruction>(v)->operands())
        if (!isa<BasicBlock>(op))
          work.push_back(op);
  }
  return false;
}

// A scalar type alone does not exclude provenance: an integer load or a
// ptrtoint followed by arithmetic can carry an object ID into memory. Only
// expressions built from literal/fresh scalars and SSA operations on them,
// or loads covered by a separate scalar-cell invariant, supply a structural
// proof that stores cannot add edges to the external
// closure. Callee formals require every actual in the complete loop call
// graph; the loop owner's formals have no such proof.
using Callers = DenseMap<const Function *, SmallVector<const CallBase *, 4>>;

enum class ScalarReturn { Fresh, Arguments, Memory, Unknown };

// Match the return sources in Walk::call, memoryFunction and Encoder::intrinsic.
// Memory effects are audited separately: a fresh result does not make a call
// pure. In particular, readonly says nothing about the provenance of a result.
ScalarReturn scalarReturn(const CallBase &c, const Function &f) {
  StringRef name = f.getName();
  if (f.isIntrinsic()) {
    if (f.getIntrinsicID() == Intrinsic::objectsize ||
        f.getIntrinsicID() == Intrinsic::is_constant)
      return ScalarReturn::Fresh; // constants in the encoder
    // Memory-free scalar intrinsics compute from their operands. Unsupported
    // intrinsics still refuse in the walker; never treat one as fresh.
    return c.doesNotAccessMemory() ? ScalarReturn::Arguments : ScalarReturn::Unknown;
  }
  if (ir::stringOperation(name) != ir::StringOperation::None ||
      name == "__vereda_object_size" || name == "__vereda_c_locale")
    return ScalarReturn::Memory;
  if (name == "memcpy" || name == "memmove" || name == "memset")
    return ScalarReturn::Arguments; // destination, including a mismatched scalar call
  if (name.starts_with("__VERIFIER_nondet_") && name != "__VERIFIER_nondet_memory")
    return ScalarReturn::Fresh;
  // The remaining ordinary declarations use the body's final fresh binding,
  // including formatted I/O (scan's count is fresh too). Special helpers and
  // functions that do not bind a result must not borrow this classification.
  if (inductionExternal(c) && !writesNothing(name, c.arg_size()) &&
      !name.starts_with("__VERIFIER_") && !name.starts_with("__ubsan_"))
    return ScalarReturn::Fresh;
  return ScalarReturn::Unknown;
}

using ScalarCells = SmallPtrSet<const GlobalVariable *, 16>;
bool storedProvenance(const Value *root, const Function *owner, const Callers &callers,
                      const ScalarCells *cells = nullptr) {
  SmallVector<const Value *, 8> work{root};
  SmallPtrSet<const Value *, 16> seen;
  while (!work.empty()) {
    const Value *v = work.pop_back_val();
    if (!seen.insert(v).second || isa<BasicBlock, ConstantInt, ConstantFP>(v))
      continue;
    if (v->getType()->isPointerTy())
      return true;
    if (auto *load = dyn_cast<LoadInst>(v)) {
      auto *g = dyn_cast<GlobalVariable>(load->getPointerOperand());
      if (cells && g && cells->contains(g) && load->isSimple() &&
          load->getType() == g->getValueType())
        continue;
      return true;
    }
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
        switch (scalarReturn(*c, *f)) {
        case ScalarReturn::Fresh:
          break;
        case ScalarReturn::Arguments:
          for (const Value *a : c->args())
            if (!isa<MetadataAsValue>(a))
              work.push_back(a);
          break;
        case ScalarReturn::Memory:
        case ScalarReturn::Unknown:
          return true;
        }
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

// An inductive provenance invariant for private scalar cells. Opaque calls
// cannot reach these addresses. Start with scalar initializers and remove any
// cell whose stores can introduce provenance, until all remaining transfers
// preserve the invariant together. Inspect the whole module, including stems
// and every actual of a helper called both before and inside this loop.
ScalarCells scalarCells(const Function *owner) {
  const Module &m = *owner->getParent();
  ScalarCells cells;
  Callers callers;
  for (const Function &f : m)
    for (const Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallBase>(&i)) {
        // Assembly can name a global in its text without an LLVM use.
        if (c->isInlineAsm())
          return {};
        if (auto *callee = ir::calledFunction(*c); callee && !callee->isDeclaration())
          callers[callee].push_back(c);
      }
  for (const GlobalVariable &g : m.globals()) {
    // Internal library state also has implicit writes in the walker.
    if (g.getName().starts_with("__vereda_") || !g.hasLocalLinkage() || !g.hasInitializer() ||
        !isa<ConstantInt, ConstantFP>(g.getInitializer()))
      continue;
    bool privateCell = all_of(g.users(), [&](const User *u) {
      if (auto *load = dyn_cast<LoadInst>(u))
        return load->isSimple() && load->getPointerOperand() == &g &&
               load->getType() == g.getValueType();
      if (auto *store = dyn_cast<StoreInst>(u))
        return store->isSimple() && store->getPointerOperand() == &g &&
               store->getValueOperand()->getType() == g.getValueType();
      return false;
    });
    if (privateCell)
      cells.insert(&g);
  }
  bool changed;
  do {
    SmallVector<const GlobalVariable *, 8> remove;
    for (const GlobalVariable *g : cells)
      for (const User *u : g->users())
        if (auto *store = dyn_cast<StoreInst>(u);
            store && storedProvenance(store->getValueOperand(), owner, callers, &cells)) {
          remove.push_back(g);
          break;
        }
    changed = !remove.empty();
    for (const GlobalVariable *g : remove)
      cells.erase(g);
  } while (changed);
  return cells;
}

struct Writes {
  const Loop &l;
  LoopWrites result;
  std::string extendedError;
  SmallVector<const AllocaInst *, 4> calleeLocals;
  SmallVector<const Value *, 4> scanStrings;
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
      result.scalarOnly &= s->getValueOperand()->getType()->isIntegerTy() ||
                           s->getValueOperand()->getType()->isFloatingPointTy();
      result.mayCopyInitialisation |= copiedInitialisation(s->getValueOperand());
      targets.push_back(s->getPointerOperand());
    }
    else if (auto *a = dyn_cast<AtomicRMWInst>(&inst)) {
      result.mayStoreProvenance = true;
      result.directStoresOnly = false;
      result.scalarOnly &= a->getValOperand()->getType()->isIntegerTy() ||
                           a->getValOperand()->getType()->isFloatingPointTy();
      targets.push_back(a->getPointerOperand());
    }
    else if (auto *x = dyn_cast<AtomicCmpXchgInst>(&inst)) {
      result.mayStoreProvenance = true;
      result.directStoresOnly = false;
      result.scalarOnly &= x->getNewValOperand()->getType()->isIntegerTy();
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
            auto slots = globalPointerSlots(*load);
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
      if (ir::registerOnlyAsm(c))
        return;
      if (!isa<CallInst>(c))
        throw Unsupported("a loop transition over jumping inline assembly");
      auto *ia = cast<InlineAsm>(c.getCalledOperand());
      bool other = false;
      unsigned arg = 0;
      for (const auto &ci : ia->ParseConstraints()) {
        if (ci.Type == InlineAsm::isLabel)
          throw Unsupported("a loop transition over jumping inline assembly");
        if (ci.Type == InlineAsm::isClobber) {
          other |= ci.Codes[0] == "{memory}";
          continue;
        }
        if (ci.Type == InlineAsm::isOutput && ci.isIndirect)
          targets.push_back(c.getArgOperand(arg));
        if (ci.isIndirect || ci.Type == InlineAsm::isInput)
          ++arg;
      }
      if (other) {
        targets.clear();
        unsigned width = c.getModule()->getDataLayout().getPointerSizeInBits();
        for (const Value *a : c.args()) {
          if (a->getType()->isPointerTy())
            targets.push_back(a);
          else if (a->getType()->isIntegerTy() && !isa<ConstantInt>(a) &&
                   a->getType()->getIntegerBitWidth() >= width)
            throw Unsupported("a loop transition over inline assembly with an integer address");
        }
        SmallVector<StringRef, 8> names;
        ir::asmNames(ia->getAsmString(), names);
        for (StringRef name : names)
          if (auto *g = dyn_cast_or_null<GlobalVariable>(ir::asmSymbol(*c.getModule(), name));
              g && !g->isConstant())
            targets.push_back(g);
      }
      result.asmEffects = true;
      result.asmExternal |= other;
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
    if (printfWrites(c, targets)) {
      result.printfEffects = true;
      return;
    }
    if (scanfWrites(c, targets, scanStrings)) {
      result.scanfEffects = true;
      return;
    }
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
      bool copy = isa<AnyMemTransferInst>(c) || name == "memcpy" || name == "memmove";
      result.scalarOnly &= !copy;
      result.mayCopyInitialisation |= copy;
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
          auto fields = globalPointerSlots(*load, callSites);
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
  // Do this only after discovering all callees and call sites. In particular,
  // a scalar first actual cannot hide a pointer-derived second actual.
  Callers callers;
  for (const CallBase *c : w.callSites)
    callers[ir::calledFunction(*c)].push_back(c);
  for (const StoreInst *s : w.result.stores)
    w.result.mayStoreProvenance |=
        storedProvenance(s->getValueOperand(), l.getHeader()->getParent(), callers);
  if (w.result.asmEffects || w.result.printfEffects || w.result.scanfEffects ||
      w.result.externalEffects || w.result.usesMappedRoots || !w.result.pointerRoots.empty() ||
      !w.result.pointerSlots.empty()) {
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
  // A string call does not add its own target to the write set. Require
  // every possible object to be covered by an independent loop write.
  for (const Value *p : w.scanStrings) {
    SmallVector<const Value *, 4> objects;
    getUnderlyingObjects(p, objects);
    if (objects.empty() || llvm::any_of(objects, [&](const Value *o) {
          return !w.result.objects.contains(o);
        }))
      throw Unsupported("a loop transition with a scanf string target not already havocked");
  }
  return std::move(w.result);
}

} // namespace

LoopWrites loopWrites(const Loop &l) {
  return scan(l);
}

// Keep the closure of a step identical for havoc and exact snapshots.
// Collect every call site even when a function body was already visited.
template <class Visit>
static void scanHeader(const Loop &loop, Callers &callers, Visit visit) {
  SmallVector<const Function *, 8> pending;
  auto scan = [&](const Instruction &i) {
    if (auto *c = dyn_cast<CallBase>(&i))
      if (auto *f = ir::calledFunction(*c); f && !f->isDeclaration()) {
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

// Follow the call graph once. Resolve destinations only after the scan:
// a formal may have further actuals at a later call site. Losing a base
// (an integer round trip, loaded pointer, opaque call, ...) widens to all
// storage, never to just the object that happened to be selected at entry.
HeaderWrites headerWrites(const Loop &loop) {
  HeaderWrites writes;
  const Function *owner = loop.getHeader()->getParent();
  SmallVector<const Value *, 8> roots;
  Callers callers;
  SmallVector<const StoreInst *, 8> stores;
  auto scan = [&](const Instruction &i) {
    if (auto *s = dyn_cast<StoreInst>(&i)) {
      stores.push_back(s);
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
          writes.external = writes.unknown = true;
        return;
      }
      const Function *f = ir::calledFunction(*c);
      if (!f)
        throw Unsupported("an unresolved induction callee");
      StringRef n = f->getName();
      auto pointer = [&](unsigned a) {
        return a < c->arg_size() && c->getArgOperand(a)->getType()->isPointerTy();
      };
      if (n == "malloc" || n == "calloc" || n == "realloc") {
        if (!c->getType()->isPointerTy() || c->arg_size() != (n == "malloc" ? 1u : 2u) ||
            (n == "realloc" && !pointer(0)))
          throw Unsupported("malformed allocation call in induction");
        writes.sites.insert(c);
        // Usually the linked realloc body provides malloc, memcpy and
        // free directly. Cover an unexpanded declaration as well.
        if (n == "realloc")
          writes.releases = writes.unknown = true;
      } else if (n == "free") {
        if (c->arg_size() != 1 || !pointer(0))
          throw Unsupported("malformed free call in induction");
        writes.releases = true;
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
                       "__vereda_check_access", "__vereda_check_deref", "__vereda_check_free"}, n))) &&
                 n != "llvm.trap" && !(f->isIntrinsic() && c->onlyReadsMemory())) {
        // Bodyless model effects, such as formatted conversion stores,
        // need not be covered by the generic readonly call handling.
        writes.external = true;
        unsigned params = c->getFunctionType()->getNumParams(), end = c->arg_size();
        StringRef format;
        bool fixed = params && params <= end && c->getFunctionType()->isVarArg() &&
                     getConstantStringInfo(c->getArgOperand(params - 1), format) &&
                     !format.contains('$');
        writes.implicitWrites = true;
        if (fixed && (n.ends_with("scanf") || ir::printsFormat(n)))
          end = params;
        for (unsigned a = 0; a < end; ++a)
          if (pointer(a))
            writes.arguments.insert(getUnderlyingObject(c->getArgOperand(a)));
      }
    } else if (!isa<LoadInst>(i) && i.mayWriteToMemory())
      writes.unknown = true;
  };
  scanHeader(loop, callers, scan);
  // An integer can carry an object ID just as a pointer can. Only bound
  // opaque-call provenance to the initial closure when every ordinary store
  // has a provenance-free source, using the complete set of callee actuals.
  auto cells = scalarCells(owner);
  for (const StoreInst *s : stores)
    writes.addsEdges |= storedProvenance(s->getValueOperand(), owner, callers, &cells);

  // Resolve both reads and writes through every call site. A second
  // offset for the same formal may be a recursive shift. In that case
  // fall back to whole objects instead of choosing one address.
  const auto &dl = owner->getDataLayout();
  auto resolve = [&](const Value *address, auto visit) {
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
      if (auto *arg = dyn_cast<Argument>(base)) {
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
        (!f->getSubprogram() && ir::stringOperation(f->getName()) != ir::StringOperation::None))
      return false;
    size_t before = out.size();
    for (const auto &bb : *f)
      if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
        out.push_back(ret->getReturnValue());
    return out.size() != before;
  };
  // Every alternative must be the direct result of a new allocation
  // in this iteration, possibly forwarded through a wrapper.
  auto allocation = [&](const Value *value) {
    if (writes.sites.empty())
      return false;
    SmallVector<const Value *, 4> work{value};
    SmallPtrSet<const Value *, 8> seen;
    bool found = false;
    while (!work.empty()) {
      auto *c = dyn_cast<CallBase>(work.pop_back_val());
      // The same wrapper may have run before this loop. Its earlier
      // result denotes a concrete object rather than a new generation.
      if (!c || (c->getFunction() == owner && !loop.contains(c)))
        return false;
      if (!seen.insert(c).second)
        continue;
      if (writes.sites.contains(c))
        found = true;
      else if (!returns(*c, work))
        return false;
    }
    return found;
  };
  for (auto *store : stores) {
    auto *dest = store->getPointerOperand();
    auto *ty = store->getValueOperand()->getType();
    // A pointer value written to an entire slot has two possible
    // effects: the slot itself can change, and a subsequent store
    // through it can reach the new target. Keep both for the walker.
    if (store->isSimple() && ty->isPointerTy() && !ty->getPointerAddressSpace() &&
        !store->getPointerAddressSpace() &&
        (isa<GlobalVariable, ConstantPointerNull>(store->getValueOperand()) ||
         allocation(store->getValueOperand()))) {
      int64_t off;
      auto *g = dyn_cast<GlobalVariable>(GetPointerBaseWithConstantOffset(dest, off, dl));
      if (g && !g->getAddressSpace() && !g->isDeclaration() && !g->isConstant() &&
          g->getValueType()->isSized() && off >= 0) {
        auto size = dl.getTypeAllocSize(g->getValueType());
        if (!size.isScalable() && uint64_t(off) <= size.getFixedValue() &&
            dl.getPointerSize() <= size.getFixedValue() - off) {
          writes.assignments.push_back({g, uint64_t(off), store->getValueOperand()});
          continue;
        }
      }
    }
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
  auto slots = [&](const LoadInst *load) {
    SmallVector<std::pair<const Value *, uint64_t>, 4> fields;
    if (load->getFunction() == owner)
      fields = globalPointerSlots(*load);
    else if (auto it = callers.find(load->getFunction()); it != callers.end())
      fields = globalPointerSlots(*load, it->second);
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
  SmallPtrSet<const Value *, 16> seen;
  while (!roots.empty() && !writes.unknown) {
    const Value *v = getUnderlyingObject(roots.pop_back_val());
    if (!seen.insert(v).second)
      continue;
    if (auto *arg = dyn_cast<Argument>(v); arg && arg->getParent() != owner) {
      auto it = callers.find(arg->getParent());
      if (it == callers.end())
        writes.unknown = true;
      else
        for (const CallBase *site : it->second) {
          if (const Value *actual = ir::calledArgument(*site, *arg))
            roots.push_back(actual);
          else
            writes.unknown = true;
        }
    } else if (auto *a = dyn_cast<AllocaInst>(v); a && a->getFunction() != owner) {
      // inductionCalls has established that this callee-local object
      // cannot survive a return. It does not exist in the header frame.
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
        writes.unknown = !slots(load);
      else if (auto *call = dyn_cast<CallBase>(i); call && writes.sites.contains(call))
        continue; // Each historical site is independently havocked.
      else if (auto *call = dyn_cast<CallBase>(i))
        writes.unknown = !returns(*call, roots);
      else
        writes.unknown = true;
    } else if (isa<Instruction, Argument, GlobalVariable>(v))
      writes.roots.insert(v);
    else
      writes.unknown = true;
  }
  return writes;
}

} // namespace vereda::analysis
