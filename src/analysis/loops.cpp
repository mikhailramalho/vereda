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

// Certify the whole path to the backedge, independently of which checks
// survived folding or which one the solver selected. In particular a second
// checked operation *after* the add could fail in an earlier iteration.
std::optional<ScalarAdd> scalarAdd(const Loop &loop, const LoopInfo &li) {
  auto *header = loop.getHeader();
  auto *entry = loop.getLoopPreheader();
  auto *latch = loop.getLoopLatch();
  if (!entry || !latch || entry != &header->getParent()->getEntryBlock() ||
      !loop.isInnermost() || loop.getParentLoop() || !hasSingleElement(li) ||
      !isa<UncondBrInst>(entry->getTerminator()))
    return std::nullopt;

  // Allow entry arguments, constants and masks (including github_5188).
  // No calls, assumptions, poison inputs or unchecked prefix arithmetic.
  auto input = [&](Value *v) {
    auto *i = dyn_cast<Instruction>(v);
    return isa<Argument, ConstantInt>(v) || (i && i->getParent() == entry);
  };
  for (Instruction &i : drop_end(*entry))
    if (i.getOpcode() != Instruction::And || !i.getType()->isIntegerTy() ||
        !input(i.getOperand(0)) || !input(i.getOperand(1)))
      return std::nullopt;

  auto *br = dyn_cast<CondBrInst>(header->getTerminator());
  auto *cmp = br ? dyn_cast<ICmpInst>(br->getCondition()) : nullptr;
  if (!cmp || cmp->hasSameSign() || cmp->getPredicate() != ICmpInst::ICMP_SGT ||
      !loop.contains(br->getSuccessor(0)) || loop.contains(br->getSuccessor(1)))
    return std::nullopt;
  // The trap is a side exit, visited outside the symbolic body. Require
  // the normal exit to return immediately so it cannot supply a different
  // overflow claim, even if the add trap was folded away.
  auto *exit = br->getSuccessor(1);
  if (!isa<ReturnInst>(exit->getTerminator()) ||
      !all_of(drop_end(*exit), [](Instruction &i) { return isa<PHINode>(i); }))
    return std::nullopt;
  auto *counter = dyn_cast<PHINode>(cmp->getOperand(0));
  auto *limit = dyn_cast<ConstantInt>(cmp->getOperand(1));
  if (!counter || counter->getParent() != header || !limit ||
      !(limit->isMinusOne() || limit->isZero()) || counter->getType()->isIntegerTy(1))
    return std::nullopt;
  auto *dec = dyn_cast<BinaryOperator>(counter->getIncomingValueForBlock(latch));
  auto *delta = dec ? dyn_cast<ConstantInt>(dec->getOperand(1)) : nullptr;
  if (!delta || !delta->isMinusOne() || dec->getOpcode() != Instruction::Add ||
      dec->getOperand(0) != counter || dec->hasNoUnsignedWrap())
    return std::nullopt;

  PHINode *acc = nullptr;
  for (PHINode &phi : header->phis()) {
    if (&phi == counter)
      continue;
    if (acc || !phi.getType()->isIntegerTy() || phi.getType()->isIntegerTy(1))
      return std::nullopt;
    acc = &phi;
  }
  if (!acc)
    return std::nullopt;
  auto *sum = dyn_cast<ExtractValueInst>(acc->getIncomingValueForBlock(latch));
  auto *add = sum ? dyn_cast<IntrinsicInst>(sum->getAggregateOperand()) : nullptr;
  if (!add || add->getIntrinsicID() != Intrinsic::sadd_with_overflow ||
      sum->getIndices()[0] != 0 || !loop.contains(add) || add->getParent() == header)
    return std::nullopt;
  Value *stride = add->getArgOperand(0) == acc ? add->getArgOperand(1) : add->getArgOperand(0);
  auto *start = acc->getIncomingValueForBlock(entry);
  auto *count = counter->getIncomingValueForBlock(entry);
  if ((add->getArgOperand(0) != acc && add->getArgOperand(1) != acc) ||
      !input(stride) || !input(start) || !input(count))
    return std::nullopt;

  auto *test = dyn_cast<CondBrInst>(add->getParent()->getTerminator());
  auto *overflow = test ? dyn_cast<ExtractValueInst>(test->getCondition()) : nullptr;
  if (!overflow || overflow->getAggregateOperand() != add ||
      overflow->getIndices()[0] != 1 || !loop.contains(test->getSuccessor(1)))
    return std::nullopt;
  auto *trap = test->getSuccessor(0);
  auto *call = dyn_cast<IntrinsicInst>(&trap->front());
  if (!call || call->getIntrinsicID() != Intrinsic::ubsantrap ||
      !cast<ConstantInt>(call->getArgOperand(0))->isZero() || trap->size() != 2 ||
      !isa<UnreachableInst>(trap->getTerminator()) || !trap->getSinglePredecessor())
    return std::nullopt;

  for (BasicBlock *bb : loop.blocks())
    for (Instruction &i : *bb) {
      if (&i == counter || &i == acc || &i == cmp || &i == br || &i == dec ||
          &i == add || &i == sum || &i == overflow || &i == test || isa<UncondBrInst>(i))
        continue;
      // Clang's redundant decrement trap can leave a constant branch.
      auto *branch = dyn_cast<CondBrInst>(&i);
      auto *c = branch ? dyn_cast<ConstantInt>(branch->getCondition()) : nullptr;
      if (!c || !loop.contains(branch->getSuccessor(c->isZero())))
        return std::nullopt;
    }
  unsigned counterIndex = counter == &header->front() ? 0 : 1;
  return ScalarAdd{start, stride, count, counterIndex, limit->isMinusOne()};
}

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
