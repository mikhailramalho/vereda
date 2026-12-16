#include "ir/low_bits.h"
#include <llvm/ADT/SetVector.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>

using namespace llvm;

namespace vereda::ir {

unsigned LowBits::zeros(const Value *v) const {
  if (auto *c = dyn_cast<ConstantInt>(v))
    return c->getValue().countr_zero();
  return facts.lookup(v);
}

unsigned LowBits::transfer(const Instruction &i) const {
  unsigned width = i.getType()->getIntegerBitWidth();
  auto operand = [&](unsigned n) { return zeros(i.getOperand(n)); };
  switch (i.getOpcode()) {
  case Instruction::PHI:
  case Instruction::Add:
  case Instruction::Sub:
  case Instruction::Or:
  case Instruction::Xor:
    for (Value *v : i.operands())
      width = std::min(width, zeros(v));
    return width;
  case Instruction::And:
    return std::max(operand(0), operand(1));
  case Instruction::Mul:
    return std::min(width, operand(0) + operand(1));
  case Instruction::Shl:
    if (auto *c = dyn_cast<ConstantInt>(i.getOperand(1)); c && c->getValue().ult(width))
      return std::min(width, operand(0) + unsigned(c->getZExtValue()));
    return 0;
  case Instruction::Trunc:
    return std::min(width, operand(0));
  case Instruction::ZExt:
  case Instruction::SExt:
    // Only a wholly zero source also proves the extended bits zero.
    return operand(0) == i.getOperand(0)->getType()->getIntegerBitWidth() ? width : operand(0);
  default:
    return 0;
  }
}

LowBits::LowBits(const Function &f) {
  // Start at full width and weaken until every incoming edge supports
  // its phi. A first dynamic violation would need an earlier bad operand.
  SetVector<const Instruction *> pending;
  for (const Instruction &i : instructions(f))
    if (i.getType()->isIntegerTy()) {
      facts[&i] = i.getType()->getIntegerBitWidth();
      pending.insert(&i);
    }
  while (!pending.empty()) {
    const Instruction *i = pending.pop_back_val();
    unsigned n = transfer(*i);
    if (facts[i] == n)
      continue;
    facts[i] = n;
    for (const User *u : i->users())
      if (auto *user = dyn_cast<Instruction>(u); user && facts.contains(user))
        pending.insert(user);
  }
}

void inferDisjoint(Function &f) {
  std::optional<LowBits> bits;
  for (Instruction &i : instructions(f)) {
    auto *op = dyn_cast<PossiblyDisjointInst>(&i);
    if (!op || !i.getType()->isIntegerTy() || op->isDisjoint())
      continue;
    for (unsigned j : {0u, 1u}) {
      Value *field = i.getOperand(j);
      if (auto *mask = dyn_cast<BinaryOperator>(field); mask && mask->getOpcode() == Instruction::And)
        field = mask->getOperand(1);
      auto *c = dyn_cast<ConstantInt>(field);
      if (!c)
        continue;
      if (!bits)
        bits.emplace(f);
      if (bits->zeros(i.getOperand(1 - j)) >= c->getValue().getActiveBits()) {
        op->setIsDisjoint(true);
        break;
      }
    }
  }
}

} // namespace vereda::ir
