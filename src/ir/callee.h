// Stage ir: identifies direct callees independently of the call's function type.
#pragma once
#include <llvm/IR/Function.h>
#include <llvm/IR/Instructions.h>

namespace vereda::ir {

// Old-style declarations and calls across modules can disagree on their
// function types. Resolving their target does not validate their signature.
inline llvm::Function *calledFunction(const llvm::CallBase &call) {
  return llvm::dyn_cast<llvm::Function>(call.getCalledOperand()->stripPointerCasts());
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
