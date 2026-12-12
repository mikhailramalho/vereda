#include "analysis/loops.h"
#include "ir/callee.h"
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

// A sequence of tests with one path to the latch. Each conditional
// branch can leave by a different edge. Only the header merges values.
// Keep the vocabulary to total operations rebuilt by Terms::substitute.
SmallVector<BasicBlock *, 4> Loops::search(const Loop *l) {
  if (threads || !l->isInnermost() || !l->getLoopLatch() || !l->getLoopPreheader())
    return {};
  SmallVector<BasicBlock *, 4> chain;
  bool read = false, exits = false;
  BasicBlock *bb = l->getHeader();
  do {
    chain.push_back(bb);
    for (Instruction &i : *bb) {
      if (isa<UncondBrInst>(i))
        continue;
      for (Value *v : i.operands())
        if (isa<UndefValue, ConstantExpr>(v) ||
            (!v->getType()->isIntOrPtrTy() && !isa<BasicBlock>(v)))
          return {};
      if (isa<CondBrInst>(i))
        continue;
      if (auto *call = dyn_cast<CallInst>(&i)) {
        auto *callee = call->getCalledFunction();
        if (!callee || !callee->isDeclaration() || !call->getType()->isVoidTy() ||
            call->hasOperandBundles())
          return {};
        if (callee->getName() == "__vereda_check_deref" && call->arg_size() == 4 &&
            call->getArgOperand(0)->getType()->isPointerTy() &&
            isa<ConstantInt>(call->getArgOperand(1)) && isa<ConstantInt>(call->getArgOperand(3)))
          continue;
        if (callee->getName() == "__vereda_check_memory_extent" && call->arg_size() == 2 &&
            call->getArgOperand(0)->getType()->isIntegerTy())
          if (auto *kind = dyn_cast<ConstantInt>(call->getArgOperand(1));
              kind && kind->getValue().ule(2))
            continue;
        return {};
      }
      if (isa<PHINode>(i)) {
        if (bb != l->getHeader())
          return {};
      } else if (auto *load = dyn_cast<LoadInst>(&i)) {
        if (!load->isSimple() || !load->getType()->isIntegerTy())
          return {};
        read = true;
      } else if (auto *cmp = dyn_cast<ICmpInst>(&i)) {
        if (!cmp->getOperand(0)->getType()->isIntegerTy())
          return {};
      } else if (!isa<GetElementPtrInst, SExtInst, ZExtInst, TruncInst, SelectInst>(i) &&
                 i.getOpcode() != Instruction::Add && i.getOpcode() != Instruction::Sub &&
                 i.getOpcode() != Instruction::Mul && i.getOpcode() != Instruction::And &&
                 i.getOpcode() != Instruction::Or && i.getOpcode() != Instruction::Xor) {
        return {};
      }
    }
    if (auto *br = dyn_cast<CondBrInst>(bb->getTerminator())) {
      bool first = l->contains(br->getSuccessor(0));
      if (first == l->contains(br->getSuccessor(1)))
        return {};
      exits = true;
      bb = br->getSuccessor(first ? 0 : 1);
    } else {
      bb = bb->getSingleSuccessor();
      if (!bb || !l->contains(bb))
        return {};
    }
  } while (bb != l->getHeader());
  if (!exits || !read || chain.size() != l->getNumBlocks())
    return {};
  return chain;
}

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

// Whether a call in a loop body is a check, a nondet value (depth 0, the
// body itself), or a call to a function that is itself free of effects:
// reads says whether it may read memory.
bool Loops::callOk(const CallBase &c, unsigned depth, bool reads) {
  const Function *f = callee(&c);
  if (!f)
    return false;
  StringRef name = f->getName();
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
    return counted.preconditions && counted.traps;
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
                     f->getIntrinsicID() == Intrinsic::lifetime_start ||
                     f->getIntrinsicID() == Intrinsic::lifetime_end || f->doesNotAccessMemory();
  if ((name == "reach_error" || name == "__vereda_error_label") && counted.reachError)
    return true;
  // A loop in the callee may not end, which would stop the loop being
  // summarised part way.
  if (!f->isDeclaration()) {
    if (depth >= 4 || f->isVarArg())
      return false;
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.isByValArgument(i) ||
          (i < f->arg_size() && f->hasParamAttribute(i, Attribute::ByVal)))
        return false;
    llvm::PointerIntPair<const Function *, 1, bool> key(f, reads);
    auto [it, inserted] = calleeOk.try_emplace(key, false);
    if (!inserted)
      return it->second;
    SmallVector<std::pair<const BasicBlock *, const BasicBlock *>, 1> backEdges;
    FindFunctionBackedges(*f, backEdges);
    if (!backEdges.empty())
      return false;
    for (const Instruction &inst : instructions(*f))
      if (!sideEffectFree(inst, depth + 1, reads))
        return false;
    calleeOk[key] = true;
    return true;
  }
  if (name.starts_with("__VERIFIER_nondet_"))
    return depth == 0 && c.getType()->isIntegerTy();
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

bool Loops::sideEffectFree(const Instruction &inst, unsigned depth, bool reads) {
  // Undef is a fresh value per use, which one iteration would fix for all.
  if (floating(inst) || any_of(inst.operands(), [](const Use &u) { return isa<UndefValue>(u); }))
    return false;
  if (auto *c = dyn_cast<CallBase>(&inst))
    return callOk(*c, depth, reads);
  if (auto *l = dyn_cast<LoadInst>(&inst))
    return reads && l->isSimple();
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
  if (isa<SCEVCouldNotCompute>(sum.trips))
    return std::nullopt;

  // The header runs once more than the body, at the exit: no effect there.
  if (any_of(*header, [](Instruction &inst) { return isa<StoreInst>(inst) || isa<CallBase>(inst); }))
    return std::nullopt;
  const DataLayout &dl = header->getDataLayout();
  for (BasicBlock *bb : l->blocks())
    for (Instruction &inst : *bb)
      if (auto *st = dyn_cast<StoreInst>(&inst)) {
        if (sum.store)
          return std::nullopt;
        sum.store = st;
      }
  if (!l->isInnermost() && !countsOnly(l)) {
    // Capture one dynamic store, not repeated writes inside an inner loop.
    if (!sum.store || any_of(l->getSubLoops(), [&](const Loop *sub) {
          return sub->contains(sum.store->getParent());
        }))
      return std::nullopt;
    sum.boundedInner = true;
  }
  const Value *object = nullptr;
  uint64_t size = 0;
  if (sum.store) {
    Type *ty = sum.store->getValueOperand()->getType();
    sum.address = dyn_cast<SCEVAddRecExpr>(se.getSCEV(sum.store->getPointerOperand()));
    if (!sum.store->isSimple() || !ty->isIntegerTy() ||
        isa<UndefValue>(sum.store->getValueOperand()) || !sum.address ||
        sum.address->getLoop() != l || !sum.address->isAffine())
      return std::nullopt;
    auto *step = dyn_cast<SCEVConstant>(sum.address->getStepRecurrence(se));
    size = dl.getTypeStoreSize(ty);
    if (!step || !step->getAPInt().isStrictlyPositive() || step->getAPInt().getActiveBits() > 32 ||
        step->getAPInt().ult(size))
      return std::nullopt;
    sum.stride = step->getAPInt().getZExtValue();
    // Element n is at first + n * stride, with no two elements overlapping
    // even as offsets wrap.
    bool overflow;
    APInt bytes = se.getUnsignedRangeMax(sum.trips).zext(128).umul_ov(APInt(128, sum.stride), overflow);
    object = base(sum.store->getPointerOperand(), l);
    if (overflow || bytes.getActiveBits() > dl.getPointerSizeInBits() || !object)
      return std::nullopt;
  }

  // Each iteration reads memory as it was before the loop, but for its own
  // element: no access reads what another iteration writes.
  for (BasicBlock *bb : l->blocks())
    for (Instruction &inst : *bb) {
      if (&inst == sum.store)
        continue;
      auto *ld = dyn_cast<LoadInst>(&inst);
      if (!ld || !object) {
        if (!sideEffectFree(inst, 0, !object))
          return std::nullopt;
        const Function *f = callee(&inst);
        sum.nondet |= f && f->isDeclaration() && f->getName().starts_with("__VERIFIER_nondet_");
        continue;
      }
      const Value *from = base(ld->getPointerOperand(), l);
      if (floating(inst) || !ld->isSimple() || !from ||
          (from == object && (se.getSCEV(ld->getPointerOperand()) != sum.address ||
                              dl.getTypeStoreSize(ld->getType()) > size)))
        return std::nullopt;
    }

  // Any other way out reports a violation and ends the path there.
  SmallVector<BasicBlock *, 4> exits;
  l->getExitBlocks(exits);
  for (BasicBlock *bb : exits) {
    if (bb == sum.exit)
      continue;
    if (!isa<UnreachableInst>(bb->getTerminator()))
      return std::nullopt;
    for (Instruction &inst : *bb)
      if (!sideEffectFree(inst, 0, !object))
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
