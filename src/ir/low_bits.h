// Stage ir: trailing zero invariants of scalar integer SSA values.
#pragma once
#include <llvm/ADT/DenseMap.h>
#include <llvm/IR/Function.h>

namespace vereda::ir {

class LowBits {
public:
  explicit LowBits(const llvm::Function &f);
  unsigned zeros(const llvm::Value *v) const;

private:
  llvm::DenseMap<const llvm::Value *, unsigned> facts;
  unsigned transfer(const llvm::Instruction &i) const;
};

void inferDisjoint(llvm::Function &f);

} // namespace vereda::ir
