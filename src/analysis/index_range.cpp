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
  ConstantRange whereSet(Value *cond, Value *index, unsigned depth = 0) {
    auto all = ConstantRange::getFull(index->getType()->getIntegerBitWidth());
    if (auto *k = dyn_cast<ConstantInt>(cond); k && k->isZero())
      return all.inverse();
    if (depth > 6)
      return all;
    if (isa<ZExtInst, SExtInst>(cond))
      return whereSet(cast<CastInst>(cond)->getOperand(0), index, depth + 1);
    if (auto *cmp = dyn_cast<ICmpInst>(cond)) {
      auto *k = dyn_cast<ConstantInt>(cmp->getOperand(1));
      if (k && cmp->getOperand(0) == index)
        return ConstantRange::makeExactICmpRegion(cmp->getPredicate(), k->getValue());
      if (k && k->isZero() && cmp->getPredicate() == ICmpInst::ICMP_NE)
        return whereSet(cmp->getOperand(0), index, depth + 1);
      return all;
    }
    using namespace PatternMatch;
    Value *a, *b;
    if (match(cond, m_LogicalAnd(m_Value(a), m_Value(b))) ||
        match(cond, m_And(m_Value(a), m_Value(b))))
      return whereSet(a, index, depth + 1).intersectWith(whereSet(b, index, depth + 1));
    auto *phi = dyn_cast<PHINode>(cond);
    if (!phi)
      return all;
    if (auto *def = dyn_cast<Instruction>(index);
        def && !dom.properlyDominates(def->getParent(), phi->getParent()))
      return all;
    auto merged = all.inverse();
    for (unsigned n = 0; n < phi->getNumIncomingValues(); ++n) {
      auto one = whereSet(phi->getIncomingValue(n), index, depth + 1);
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
    for (auto [call, cond] : guards)
      if (dom.dominates(call, use))
        narrow(whereSet(cond, index));
    if (auto *op = dyn_cast<BinaryOperator>(index); op && isa<ConstantInt>(op->getOperand(1)))
      narrow(numerical::evalBinary(op->getOpcode(), at(op->getOperand(0), use),
                                   cast<ConstantInt>(op->getOperand(1))->getValue()));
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
