// Stage ir: integer ranges implied by explicit control flow.
#pragma once
#include <llvm/IR/ConstantRange.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Instructions.h>

namespace vereda::ir {

// Use only explicit comparisons on edges leading to the value's use. In
// particular, do not infer a divisor range from the division being defined.
inline llvm::ConstantRange guardedRange(const llvm::Value *v, const llvm::BasicBlock *at,
                                        const llvm::BasicBlock *next, llvm::DominatorTree &dt,
                                        bool guardedBounds = false) {
  using namespace llvm;
  if (auto *constant = dyn_cast<ConstantInt>(v))
    return ConstantRange(constant->getValue());
  auto range = ConstantRange::getFull(v->getType()->getIntegerBitWidth());
  if (!isa<Instruction, Argument>(v))
    return range;
  for (auto *node = dt.getNode(at); node; node = node->getIDom(), next = nullptr) {
    auto *block = node->getBlock();
    if (auto *def = dyn_cast<Instruction>(v); def && !dt.dominates(def->getParent(), block))
      break;
    auto *branch = dyn_cast<CondBrInst>(block->getTerminator());
    if (!branch || branch->getSuccessor(0) == branch->getSuccessor(1))
      continue;
    auto *cmp = dyn_cast<ICmpInst>(branch->getCondition());
    if (!cmp)
      continue;
    bool swapped = cmp->getOperand(0) != v;
    if (swapped && (!guardedBounds || cmp->getOperand(1) != v))
      continue;
    auto *rhs = cmp->getOperand(swapped ? 0 : 1);
    auto *bound = dyn_cast<ConstantInt>(rhs);
    if (!bound && !guardedBounds)
      continue;
    for (unsigned i : {0u, 1u}) {
      auto *succ = branch->getSuccessor(i);
      if (next ? next == succ : dt.dominates(BasicBlockEdge(block, succ), at)) {
        auto pred = i ? cmp->getInversePredicate() : cmp->getPredicate();
        if (swapped)
          pred = ICmpInst::getSwappedPredicate(pred);
        if (bound) {
          range = range.intersectWith(ConstantRange::makeExactICmpRegion(pred, bound->getValue()));
          continue;
        }
        // A guard can compare against a variable with its own dominating
        // constant constraints. Query them at the comparison so that an
        // edge taken later cannot constrain an earlier iteration.
        auto limit = guardedRange(rhs, cmp->getParent(), nullptr, dt);
        range = range.intersectWith(ConstantRange::makeAllowedICmpRegion(pred, limit));
      }
    }
  }
  return range;
}

} // namespace vereda::ir
