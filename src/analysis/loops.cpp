#include "analysis/loops.h"
#include "ir/callee.h"
#include "ir/sanitizer.h"
#include "util/assert.h"

#include <llvm/Analysis/CFG.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Intrinsics.h>
#include <llvm/IR/Module.h>

using namespace llvm;

namespace vereda::analysis {

Loops::Loops(Function &f, DominatorTree &dt, LoopInfo &li, const TargetLibraryInfoImpl &tlii,
             Counted counted, bool threads)
    : tli(tlii, &f), ac(f), se(f, tli, ac, dt, li), counted(counted), threads(threads) {}

const Summary *Loops::summary(const Loop *l) {
  if (auto it = cache.find(l); it != cache.end())
    return it->second ? &*it->second : nullptr;
  // Populate inner loops first in post-order so match(), countsOnly() and
  // atScope() read cached subloop summaries instead of recursing.
  SmallVector<std::pair<const Loop *, bool>, 8> work{{l, false}};
  while (!work.empty()) {
    auto [cur, ready] = work.pop_back_val();
    if (cache.contains(cur))
      continue;
    if (!ready) {
      work.push_back({cur, true});
      for (const Loop *sub : cur->getSubLoops())
        if (!cache.contains(sub))
          work.push_back({sub, false});
      continue;
    }
    cache.try_emplace(cur, match(cur));
  }
  auto it = cache.find(l);
  return it->second ? &*it->second : nullptr;
}

const SCEV *Loops::evolution(Value *v, const Loop *l) {
  const SCEV *e = se.getSCEV(v);
  if (!summary(l) || cache.find(l)->second->recurrences.empty())
    return e;
  return SCEVParameterRewriter::rewrite(e, se, cache.find(l)->second->recurrences);
}

// Fold completed inner loops, including recurrences recovered for their
// accumulators, before deriving the enclosing loop's update.
const SCEV *Loops::atScope(Value *v, const Loop *l) {
  const SCEV *e = se.getSCEV(v);
  for (const Loop *sub : l->getSubLoops()) {
    auto it = cache.find(sub);
    if (it != cache.end() && it->second && !it->second->recurrences.empty())
      e = SCEVParameterRewriter::rewrite(e, se, it->second->recurrences);
  }
  return se.getSCEVAtScope(e, l);
}

// The walker encodes floats with the solver's own terms, which a summary
// cannot rewrite for another index.
static bool floating(const Instruction &inst) {
  auto fp = [](Type *ty) { return ty->getScalarType()->isFloatingPointTy(); };
  return fp(inst.getType()) || any_of(inst.operands(), [&](const Use &u) { return fp(u->getType()); });
}

// The function inst calls directly, if it is a call: a K&R call has a
// mismatched type, which only the cast hides.
static const Function *callee(const Instruction *inst) {
  auto *c = dyn_cast_or_null<CallBase>(inst);
  return c ? ir::calledFunction(*c) : nullptr;
}

static bool isErrorCall(const Instruction *inst) {
  const Function *f = callee(inst);
  StringRef name = f ? f->getName() : "";
  const auto *call = dyn_cast_or_null<CallBase>(inst);
  return name == "reach_error" || name == "__VERIFIER_error" || name == "__vereda_error_label" ||
         (call && isAssertFail(name, call->arg_size()));
}

// Inspect each callee once for effects that cannot be replayed by the
// lambda. The frame proof itself observes every dynamic invocation.
struct Loops::Body {
  SmallVector<LoadInst *, 4> reads;
  SmallVector<StoreInst *, 4> writes;
  DenseMap<const Function *, bool> callees;
  SmallVector<Function *, 2> nested;
  bool nondet = false;
};

bool Loops::callOk(const CallBase &c, unsigned depth, Body &body) {
  Function *f = ir::calledFunction(c);
  if (!f || !isa<CallInst>(c) || c.hasOperandBundles())
    return false;
  StringRef name = f->getName();
  if (!f->isDeclaration() && (name.starts_with("__vereda_") || name.starts_with("__ubsan_")))
    return false;
  if (name == "__vereda_check_divisor" || name == "__vereda_check_count_zero" ||
      name == "__vereda_check_float_cast_overflow" || name == "__vereda_check_memory_extent") {
    auto *ok = dyn_cast<ConstantInt>(c.getArgOperand(0));
    return (ok && ok->isOne()) || counted.preconditions;
  }
  if (name == "__ubsan_handle_nonnull_arg" || name == "__vereda_check_nonnull" ||
      name == "__vereda_check_call" || name == "__vereda_check_alignment" ||
      name == "__vereda_check_deref" || name == "__vereda_check_access" ||
      name == "__vereda_check_same_object")
    return counted.preconditions;
  if (name == "__ubsan_handle_divrem_overflow_abort")
    return counted.preconditions && counted.traps &&
           ir::divremOperandBits(c) <= c.getModule()->getDataLayout().getPointerSizeInBits();
  if (name == "__ubsan_handle_invalid_builtin_abort") {
    auto *data = dyn_cast<GlobalVariable>(c.getArgOperand(0)->stripPointerCasts());
    auto *init = data && data->hasInitializer() ? dyn_cast<ConstantStruct>(data->getInitializer())
                                               : nullptr;
    auto *kind = init ? dyn_cast<ConstantInt>(init->getOperand(1)) : nullptr;
    return kind && kind->getZExtValue() < 2 && counted.preconditions;
  }
  if (name == "__ubsan_handle_float_cast_overflow_abort")
    return counted.preconditions;
  if (f->isIntrinsic())
    return name.starts_with("llvm.ubsantrap")
               ? counted.traps
               : f->getIntrinsicID() == Intrinsic::prefetch ||
                     (f->doesNotAccessMemory() && !c.doesNotReturn() &&
                      f->getIntrinsicID() != Intrinsic::returnaddress);
  if ((name == "reach_error" || name == "__vereda_error_label") && counted.reachError)
    return true;
  // Reject recursion. The walker must fully expand any callee loops.
  if (!f->isDeclaration()) {
    if (depth >= 4 || f->isVarArg() || c.getFunctionType() != f->getFunctionType() ||
        (!f->getSubprogram() && (name == "strlen" || name == "memcmp" ||
                                 name == "memchr" || name == "bcmp" ||
                                 !ir::stringOperands(c).empty() ||
                                 !ir::stringArrayOperands(c).empty())))
      return false;
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.isByValArgument(i) ||
          (i < f->arg_size() && f->hasParamAttribute(i, Attribute::ByVal)))
        return false;
    auto [it, inserted] = body.callees.try_emplace(f, false);
    if (!inserted)
      return it->second;
    SmallVector<std::pair<const BasicBlock *, const BasicBlock *>, 1> backEdges;
    FindFunctionBackedges(*f, backEdges);
    if (!backEdges.empty())
      body.nested.push_back(f);
    for (Instruction &inst : instructions(*f))
      if (!collect(inst, depth + 1, body))
        return false;
    body.callees[f] = true;
    return true;
  }
  if (name.starts_with("__VERIFIER_nondet_")) {
    body.nondet = true;
    return c.arg_empty() && c.getType()->isIntegerTy();
  }
  if (name == "__VERIFIER_assert" || (name == "assert" && c.arg_size() == 1) || isErrorCall(&c))
    return counted.assertions;
  // The abort after a violation, which already ended the path.
  if (name == "abort" || name == "exit" || name == "_Exit") {
    if (!isErrorCall(c.getPrevNode()))
      return false;
    const Function *pf = callee(c.getPrevNode());
    if (pf->getName() == "reach_error" && counted.reachError)
      return true;
    return pf->isDeclaration() && counted.assertions;
  }
  return false;
}

bool Loops::collect(Instruction &inst, unsigned depth, Body &body) {
  // Undef is a fresh value per use, which one iteration would fix for all.
  if (floating(inst) || any_of(inst.operands(), [](const Use &u) { return isa<UndefValue>(u); }))
    return false;
  if (auto *c = dyn_cast<CallBase>(&inst))
    return callOk(*c, depth, body);
  if (auto *l = dyn_cast<LoadInst>(&inst)) {
    body.reads.push_back(l);
    return l->isSimple() && !l->getPointerAddressSpace() && !l->getType()->isScalableTy();
  }
  if (auto *s = dyn_cast<StoreInst>(&inst)) {
    body.writes.push_back(s);
    return s->isSimple() && !s->getPointerAddressSpace() &&
           s->getValueOperand()->getType()->isIntegerTy();
  }
  if (isa<UnreachableInst>(inst)) { // as the walker reads it
    auto *prev = dyn_cast_or_null<CallBase>(inst.getPrevNode());
    return counted.assertions || (prev && prev->doesNotReturn());
  }
  if (inst.isTerminator())
    return isa<UncondBrInst, CondBrInst, SwitchInst, ReturnInst>(inst);
  return !isa<AllocaInst>(inst) && !inst.mayHaveSideEffects() && !inst.mayReadFromMemory();
}

// The global, or alloca from before l, that p points into, if it is one.
const Value *Loops::base(const Value *p, const Loop *l) {
  auto *u = dyn_cast<SCEVUnknown>(se.getPointerBase(se.getSCEV(const_cast<Value *>(p))));
  const Value *v = u ? u->getValue() : nullptr;
  if (isa_and_nonnull<GlobalVariable>(v))
    return v;
  auto *a = dyn_cast_or_null<AllocaInst>(v);
  return a && !l->contains(a) ? a : nullptr;
}

// Whether l, which has loops inside, has nothing to walk: no store, no
// load (whose checks a summary would drop, and which may set an inner
// loop's count), no call but intrinsics and no exit but its header's, and
// each loop inside has a summary, so a count (its other exits end a path,
// so they would leave l too). The walker then summarises l without
// walking the loops inside, with the values SCEV gives its header after
// them (#504).
bool Loops::countsOnly(const Loop *l) {
  if (l->getExitingBlock() != l->getHeader())
    return false;
  for (BasicBlock *bb : l->blocks())
    for (Instruction &inst : *bb)
      if (isa<StoreInst, LoadInst>(inst) || (isa<CallBase>(inst) && !isa<IntrinsicInst>(inst)))
        return false;
  return all_of(l->getSubLoops(), [&](const Loop *sub) {
    auto it = cache.find(sub);
    return it != cache.end() && it->second.has_value();
  });
}

std::optional<Summary> Loops::match(const Loop *l) {
  BasicBlock *header = l->getHeader();
  auto *br = dyn_cast<CondBrInst>(header->getTerminator());
  if (threads || !l->getLoopPreheader() || !l->getLoopLatch() || !br ||
      l->contains(br->getSuccessor(0)) == l->contains(br->getSuccessor(1)))
    return std::nullopt;
  Summary sum;
  sum.exit = br->getSuccessor(l->contains(br->getSuccessor(0)) ? 1 : 0);
  sum.trips = se.getExitCount(l, header);
  if (isa<SCEVCouldNotCompute>(sum.trips) || se.getTypeSizeInBits(sum.trips->getType()) > 128)
    return std::nullopt;

  // The header runs once more than the body. The symbolic iteration
  // excludes that final visit, so even a load could lose an access check.
  if (any_of(*header, [](Instruction &i) { return i.mayReadOrWriteMemory() || isa<CallBase>(i); }))
    return std::nullopt;
  const DataLayout &dl = header->getDataLayout();
  Body body;
  for (BasicBlock *bb : l->blocks())
    for (Instruction &inst : *bb)
      if (!collect(inst, 0, body))
        return std::nullopt;
  sum.nondet = body.nondet;
  sum.nestedCallees = std::move(body.nested);
  if (!l->isInnermost() && !countsOnly(l)) {
    if (body.writes.empty())
      return std::nullopt;
    sum.boundedInner = true;
  }
  if (!body.writes.empty()) {
    sum.element = body.writes.front()->getValueOperand()->getType();
    uint64_t size = dl.getTypeStoreSize(sum.element);
    for (auto *st : body.writes) {
      if (st->getValueOperand()->getType() != sum.element)
        return std::nullopt;
      if (!sum.address && st->getFunction() == header->getParent()) {
        auto *ar = dyn_cast<SCEVAddRecExpr>(
            se.getSCEV(st->getPointerOperand()));
        if (ar && ar->getLoop() == l && ar->isAffine())
          sum.address = ar;
      }
    }
    sum.stride = size;
    if (sum.address) {
      auto *step = dyn_cast<SCEVConstant>(sum.address->getStepRecurrence(se));
      if (!step || !step->getAPInt().isStrictlyPositive() ||
          step->getAPInt().getActiveBits() > 32 || step->getAPInt().ult(size))
        return std::nullopt;
      sum.stride = step->getAPInt().getZExtValue();
    }
    // Increasing addresses occupy disjoint byte ranges even modulo the
    // pointer width, provided the entire span fits.
    bool overflow;
    APInt count = se.getUnsignedRangeMax(sum.trips).zextOrTrunc(128);
    APInt bytes = count.umul_ov(APInt(128, sum.stride), overflow);
    sum.checkSpan = overflow || bytes.getActiveBits() > dl.getPointerSizeInBits();

    // A single affine write and reads at the same address or in separate
    // static objects discharge the frame directly. Otherwise check the
    // actual accesses under the iteration guard in the walker.
    sum.proveFrame = !sum.address || body.writes.size() != 1;
    if (!sum.proveFrame) {
      const Value *object = base(body.writes.front()->getPointerOperand(), l);
      sum.proveFrame = !object;
      for (auto *ld : body.reads) {
        if (ld->getFunction() != header->getParent()) {
          sum.proveFrame = true;
          break;
        }
        auto *p = ld->getPointerOperand();
        if (se.getSCEV(p) == sum.address && dl.getTypeStoreSize(ld->getType()) <= size)
          continue;
        auto *from = base(p, l);
        if (!object || !from || from == object) {
          sum.proveFrame = true;
          break;
        }
      }
    }
  }

  // Any other way out reports a violation and ends the path there.
  SmallVector<BasicBlock *, 4> exits;
  l->getExitBlocks(exits);
  for (BasicBlock *bb : exits) {
    if (bb == sum.exit)
      continue;
    if (!isa<UnreachableInst>(bb->getTerminator()))
      return std::nullopt;
    Body failure;
    for (Instruction &inst : *bb)
      if (!collect(inst, 0, failure))
        return std::nullopt;
    if (!failure.writes.empty() || !failure.nested.empty() ||
        (sum.element && !failure.reads.empty()))
      return std::nullopt;
  }
  if (any_of(predecessors(sum.exit), [&](BasicBlock *p) { return p != header; }))
    return std::nullopt;
  if (!l->isInnermost()) {
    // Resolve triangular dependencies in topological order. Only proven
    // recurrences enter the substitution map; cycles remain unresolved.
    bool progress;
    do {
      progress = false;
      for (PHINode &phi : header->phis()) {
        if (sum.recurrences.contains(&phi))
          continue;
        if (!phi.getType()->isIntegerTy())
          continue;
        auto *unknown = dyn_cast<SCEVUnknown>(se.getSCEV(&phi));
        if (!unknown || unknown->getValue() != &phi)
          continue;
        const SCEV *next =
            atScope(phi.getIncomingValueForBlock(l->getLoopLatch()), l);
        const SCEV *step = SCEVParameterRewriter::rewrite(
            se.getMinusSCEV(next, unknown), se, sum.recurrences);
        // Cancellation must remove every dependency on this iteration's state.
        // The recurrence is bitvector addition, without a no-wrap assumption.
        if (se.isLoopInvariant(step, l))
          sum.recurrences[&phi] = se.getAddRecExpr(
              se.getSCEV(phi.getIncomingValueForBlock(l->getLoopPreheader())),
              step, l, SCEV::FlagAnyWrap);
        else if (auto *delta = dyn_cast<SCEVAddRecExpr>(step);
                 delta && delta->getLoop() == l && delta->isAffine() &&
                 se.isLoopInvariant(delta->getStart(), l) &&
                 se.isLoopInvariant(delta->getStepRecurrence(se), l)) {
          // Integrate a + b*k in the ring of bitvectors. All coefficients
          // must be invariant once the recurrences proved for other header
          // phis are substituted.
          SmallVector<SCEVUse, 3> coefficients{
              se.getSCEV(phi.getIncomingValueForBlock(l->getLoopPreheader())),
              delta->getStart(), delta->getStepRecurrence(se)};
          sum.recurrences[&phi] =
              se.getAddRecExpr(coefficients, l, SCEV::FlagAnyWrap);
        }
        progress |= sum.recurrences.contains(&phi);
      }
    } while (progress);
  }
  return sum;
}

} // namespace vereda::analysis
