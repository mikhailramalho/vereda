// Stage ir: closed static memory addresses for exact recurrent-state proofs.
#pragma once
#include "util/assert.h"
#include <cstdint>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GetElementPtrTypeIterator.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Operator.h>

namespace vereda::ir {
inline bool recurrentIntegerObject(llvm::Type *ty) {
  if (ty->isIntegerTy())
    return true;
  auto *array = llvm::dyn_cast<llvm::ArrayType>(ty);
  return array && recurrentIntegerObject(array->getElementType());
}
inline bool recurrentInitialiser(const llvm::Constant *c) {
  if (llvm::isa<llvm::ConstantInt, llvm::ConstantAggregateZero,
                llvm::ConstantDataSequential>(c))
    return true;
  if (!llvm::isa<llvm::ConstantArray>(c))
    return false;
  for (const llvm::Use &u : c->operands())
    if (!recurrentInitialiser(llvm::cast<llvm::Constant>(u.get())))
      return false;
  return true;
}
// A call to one of these bodyless functions ends the run, and the walker
// ends the path there, whatever the arguments.
inline bool recurrentEnd(const llvm::Function &f, unsigned args) {
  llvm::StringRef name = f.getName();
  return f.isDeclaration() && (name == "abort" || name == "exit" || name == "_Exit" ||
                               isAssertFail(name, args));
}
// Every intermediate address stays within the same statically sized object.
// Thus an inbounds promise on these constant GEPs cannot introduce poison.
inline const llvm::GlobalVariable *recurrentGlobal(const llvm::Value *v,
                                                   const llvm::DataLayout &dl,
                                                   uint64_t bytes = 0,
                                                   uint64_t align = 1) {
  uint64_t offset = 0;
  while (auto *gep = llvm::dyn_cast<llvm::GEPOperator>(v)) {
    unsigned bits = dl.getIndexTypeSizeInBits(gep->getType());
    if (!bits || bits > 64 || gep->getInRange() ||
        !recurrentIntegerObject(gep->getSourceElementType()))
      return nullptr;
    uint64_t max = (uint64_t(1) << (bits - 1)) - 1;
    for (auto it = llvm::gep_type_begin(gep), end = llvm::gep_type_end(gep);
         it != end; ++it) {
      auto *index = llvm::dyn_cast<llvm::ConstantInt>(it.getOperand());
      if (!index || index->isNegative() ||
          index->getValue().getActiveBits() >= bits)
        return nullptr;
      uint64_t stride = dl.getTypeAllocSize(it.getIndexedType());
      uint64_t n = index->getZExtValue();
      if (offset > max || (stride && n > (max - offset) / stride))
        return nullptr;
      offset += n * stride;
    }
    v = gep->getPointerOperand();
  }
  auto *g = llvm::dyn_cast<llvm::GlobalVariable>(v);
  if (!g || !g->hasInitializer() || g->isThreadLocal() ||
      g->isExternallyInitialized() ||
      !recurrentIntegerObject(g->getValueType()) ||
      !recurrentInitialiser(g->getInitializer()))
    return nullptr;
  uint64_t size = dl.getTypeAllocSize(g->getValueType());
  return offset <= size && bytes <= size - offset &&
                 g->getAlign().valueOrOne().value() >= align &&
                 offset % align == 0
             ? g
             : nullptr;
}
} // namespace vereda::ir
