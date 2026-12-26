#include "analysis/index_range.h"
#include "analysis/numerical.h"

#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LazyValueInfo.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/PatternMatch.h>

using namespace llvm;

namespace vereda::analysis {

// Whether f returns only if arg is not zero, as a hand-written assume does.
static bool returnsOnlyIfSet(Argument &arg) {
  using namespace PatternMatch;
  Function &f = *arg.getParent();
  if (f.isDeclaration() || f.isInterposable())
    return false;
  SmallPtrSet<BasicBlock *, 8> seen{&f.getEntryBlock()};
  SmallVector<BasicBlock *> work{&f.getEntryBlock()};
  while (!work.empty()) {
    auto *bb = work.pop_back_val();
    auto *end = bb->getTerminator();
    if (isa<ReturnInst>(end))
      return false;
    CmpPredicate pred;
    BasicBlock *set, *unset;
    // With arg zero only one successor of a test against zero is possible.
    if (auto *br = dyn_cast<CondBrInst>(end); br && br->getCondition() == &arg) {
      if (seen.insert(br->getSuccessor(1)).second)
        work.push_back(br->getSuccessor(1));
      continue;
    }
    if (match(end, m_Br(m_ICmp(pred, m_Specific(&arg), m_Zero()), set, unset)) &&
        ICmpInst::isEquality(pred)) {
      BasicBlock *next = pred == ICmpInst::ICMP_EQ ? set : unset;
      if (seen.insert(next).second)
        work.push_back(next);
      continue;
    }
    for (BasicBlock *next : successors(bb))
      if (seen.insert(next).second)
        work.push_back(next);
  }
  return true;
}

struct IndexRanges::Facts {
  AssumptionCache assumptions;
  LazyValueInfo values;
  DominatorTree dom;
  LoopInfo loops;
  TargetLibraryInfoImpl names;
  TargetLibraryInfo library;
  ScalarEvolution evolution;
  // Calls that return only if this argument is not zero.
  SmallVector<std::pair<CallInst *, Value *>> guards;

  explicit Facts(Function &f)
      : assumptions(f), values(&f, &assumptions), dom(f), loops(dom),
        names(f.getParent()->getTargetTriple()), library(names),
        evolution(f, library, assumptions, dom, loops) {
    for (Instruction &i : instructions(f))
      if (auto *c = dyn_cast<CallInst>(&i))
        if (Function *callee = c->getCalledFunction())
          for (Argument &arg : callee->args())
            if (arg.getType()->isIntegerTy() && returnsOnlyIfSet(arg))
              guards.push_back({c, c->getArgOperand(arg.getArgNo())});
  }

  // Values of index for which cond is not zero. Every test of index found
  // here runs between its definition and the use of cond. A phi keeps that
  // only below the block of the definition: at a loop header, it may hold a
  // test of the value index had in the round before.
  // Compute both polarities directly. Complementing an overapproximation
  // of the true arm would underapproximate the false arm.
  using Conditions = DenseMap<std::pair<Value *, unsigned>, ConstantRange>;
  ConstantRange whereSet(Value *cond, Value *index, bool set, Conditions &memo) {
    auto all = ConstantRange::getFull(index->getType()->getIntegerBitWidth());
    auto key = std::make_pair(cond, unsigned(set));
    auto [it, fresh] = memo.try_emplace(key, all);
    if (!fresh)
      return it->second; // A cyclic dependency is unconstrained.
    auto result = conditionRange(cond, index, set, memo);
    memo.find(key)->second = result;
    return result;
  }

  ConstantRange conditionRange(Value *cond, Value *index, bool set, Conditions &memo) {
    auto all = ConstantRange::getFull(index->getType()->getIntegerBitWidth());
    if (auto *k = dyn_cast<ConstantInt>(cond))
      return k->isZero() == set ? all.inverse() : all;
    if (isa<ZExtInst, SExtInst>(cond))
      return whereSet(cast<CastInst>(cond)->getOperand(0), index, set, memo);
    if (auto *cmp = dyn_cast<ICmpInst>(cond)) {
      auto pred = set ? cmp->getPredicate() : cmp->getInversePredicate();
      Value *x = cmp->getOperand(0), *y = cmp->getOperand(1);
      if (isa<ConstantInt>(x)) {
        std::swap(x, y);
        pred = ICmpInst::getSwappedPredicate(pred);
      }
      auto *k = dyn_cast<ConstantInt>(y);
      if (k && x == index)
        return ConstantRange::makeExactICmpRegion(pred, k->getValue());
      if (k && k->isZero() && ICmpInst::isEquality(pred))
        return whereSet(x, index, pred == ICmpInst::ICMP_NE, memo);
      return all;
    }
    using namespace PatternMatch;
    Value *a, *b;
    if (cond->getType()->isIntegerTy(1) && match(cond, m_Not(m_Value(a))))
      return whereSet(a, index, !set, memo);
    if (auto *sel = dyn_cast<SelectInst>(cond)) {
      auto arm = [&](bool taken) {
        return whereSet(sel->getCondition(), index, taken, memo)
            .intersectWith(whereSet(sel->getOperand(taken ? 1 : 2), index, set, memo));
      };
      return arm(true).unionWith(arm(false));
    }
    bool both = match(cond, m_And(m_Value(a), m_Value(b)));
    if (both || match(cond, m_Or(m_Value(a), m_Value(b)))) {
      // For wider integers, zero AND does not imply a zero operand.
      if (both && !set && !cond->getType()->isIntegerTy(1))
        return all;
      auto lhs = whereSet(a, index, set, memo);
      auto rhs = whereSet(b, index, set, memo);
      return both == set ? lhs.intersectWith(rhs) : lhs.unionWith(rhs);
    }
    auto *phi = dyn_cast<PHINode>(cond);
    if (!phi)
      return all;
    if (auto *def = dyn_cast<Instruction>(index);
        def && !dom.properlyDominates(def->getParent(), phi->getParent()))
      return all;
    auto merged = all.inverse();
    for (unsigned n = 0; n < phi->getNumIncomingValues(); ++n) {
      auto one = whereSet(phi->getIncomingValue(n), index, set, memo);
      if (!one.isFullSet() && !one.isEmptySet())
        one = one.intersectWith(
            values.getConstantRangeOnEdge(index, phi->getIncomingBlock(n), phi->getParent(), phi));
      merged = merged.unionWith(one);
    }
    return merged;
  }

  // The values index can have when use runs.
  ConstantRange at(Value *index, Instruction *use) {
    auto range = values.getConstantRange(index, use, /*UndefAllowed=*/false);
    auto narrow = [&](const ConstantRange &other) {
      range = range.intersectWith(other, ConstantRange::Signed);
    };
    narrow(evolution.getSignedRange(evolution.getSCEV(index)));
    Conditions memo;
    for (auto [call, cond] : guards)
      if (dom.dominates(call, use))
        narrow(whereSet(cond, index, true, memo));
    if (auto *op = dyn_cast<BinaryOperator>(index)) {
      Value *x = op->getOperand(0), *y = op->getOperand(1);
      if (op->isCommutative() && isa<ConstantInt>(x))
        std::swap(x, y);
      if (auto *k = dyn_cast<ConstantInt>(y))
        narrow(numerical::evalBinary(op->getOpcode(), at(x, use), k->getValue()));
    }
    if (isa<ZExtInst, SExtInst>(index))
      narrow(numerical::evalCast(cast<CastInst>(index)->getOpcode(),
                                 at(cast<CastInst>(index)->getOperand(0), use),
                                 index->getType()->getIntegerBitWidth()));
    return range;
  }
};

IndexRanges::IndexRanges() = default;
IndexRanges::~IndexRanges() = default;

uint64_t IndexRanges::magnitude(Value *index, Instruction *use) {
  auto &known = facts[use->getFunction()];
  if (!known)
    known = std::make_unique<Facts>(*use->getFunction());
  auto range = known->at(index, use);
  if (range.isEmptySet())
    return 0;
  return std::max(range.getSignedMin().abs().getLimitedValue(),
                  range.getSignedMax().abs().getLimitedValue());
}

} // namespace vereda::analysis
