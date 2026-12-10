// Stage ir: identifies direct callees independently of the call's function type.
#pragma once
#include <llvm/IR/Function.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/Instructions.h>

namespace vereda::ir {

// Old-style declarations and calls across modules can disagree on their
// function types. Resolving their target does not validate their signature.
inline llvm::Function *calledFunction(const llvm::CallBase &call) {
  return llvm::dyn_cast<llvm::Function>(call.getCalledOperand()->stripPointerCasts());
}

// The ordinary walk models these calls by fresh register outputs and no
// program-memory writes. Labels and exceptional control flow are not calls.
inline bool registerOnlyAsm(const llvm::CallBase &call) {
  auto *ia = llvm::dyn_cast<llvm::InlineAsm>(call.getCalledOperand());
  if (!ia || !llvm::isa<llvm::CallInst>(call))
    return false;
  for (const llvm::InlineAsm::ConstraintInfo &ci : ia->ParseConstraints())
    if ((ci.Type == llvm::InlineAsm::isOutput && ci.isIndirect) ||
        (ci.Type == llvm::InlineAsm::isClobber && ci.Codes[0] == "{memory}") ||
        ci.Type == llvm::InlineAsm::isLabel)
      return false;
  return true;
}

// A formal without an actual of the same type has no known value. Extra
// actuals do not bind any formal.
inline llvm::Value *calledArgument(const llvm::CallBase &call,
                                  const llvm::Argument &formal) {
  unsigned index = formal.getArgNo();
  if (index >= call.arg_size())
    return nullptr;
  llvm::Value *actual = call.getArgOperand(index);
  return actual->getType() == formal.getType() ? actual : nullptr;
}

} // namespace vereda::ir
