// Stage analysis: integer ranges implied by explicit control flow.
#pragma once
#include <llvm/IR/ConstantRange.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Instructions.h>

namespace vereda::analysis {

// Use only explicit comparisons on edges leading to the value's use. In
// particular, do not infer a divisor range from the division being defined.
inline llvm::ConstantRange guardedRange(const llvm::Value *v, const llvm::BasicBlock *at,
                                        const llvm::BasicBlock *next, llvm::DominatorTree &dt) {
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
    if (!cmp || cmp->getOperand(0) != v)
      continue;
    auto *bound = dyn_cast<ConstantInt>(cmp->getOperand(1));
    if (!bound)
      continue;
    for (unsigned i : {0u, 1u}) {
      auto *succ = branch->getSuccessor(i);
      if (next ? next == succ : dt.dominates(BasicBlockEdge(block, succ), at)) {
        auto pred = i ? cmp->getInversePredicate() : cmp->getPredicate();
        range = range.intersectWith(ConstantRange::makeExactICmpRegion(pred, bound->getValue()));
      }
    }
  }
  return range;
}

} // namespace vereda::analysis
