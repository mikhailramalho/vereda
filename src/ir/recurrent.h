// Stage ir: closed static memory addresses for exact recurrent-state proofs.
#pragma once
#include "util/assert.h"
#include <cstdint>
#include <optional>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GetElementPtrTypeIterator.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/Support/KnownBits.h>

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
// These scalar intrinsics are total, including their overflow result. Only
// their two integer fields may escape into the recurrent register state.
inline bool recurrentOverflow(const llvm::Value *v) {
  auto *c = llvm::dyn_cast<llvm::IntrinsicInst>(v);
  if (!c)
    return false;
  switch (c->getIntrinsicID()) {
  case llvm::Intrinsic::sadd_with_overflow:
  case llvm::Intrinsic::uadd_with_overflow:
  case llvm::Intrinsic::ssub_with_overflow:
  case llvm::Intrinsic::usub_with_overflow:
  case llvm::Intrinsic::smul_with_overflow:
  case llvm::Intrinsic::umul_with_overflow:
    if (!c->getArgOperand(0)->getType()->isIntegerTy() || c->hasOperandBundles() ||
        c->doesNotReturn() || c->getCalledFunction()->doesNotReturn())
      return false;
    // Input declarations may carry promises absent from canonical intrinsics.
    // They must not be erased and then admitted as total arithmetic.
    for (auto attrs : {c->getAttributes(), c->getCalledFunction()->getAttributes()}) {
      if (attrs.getRetAttrs().hasAttributes())
        return false;
      for (unsigned i = 0; i < c->arg_size(); ++i)
        if (attrs.getParamAttrs(i).hasAttributes())
          return false;
    }
    return true;
  default:
    return false;
  }
}
inline bool recurrentOverflowField(const llvm::Instruction &i) {
  auto *e = llvm::dyn_cast<llvm::ExtractValueInst>(&i);
  return e && e->getNumIndices() == 1 && *e->idx_begin() < 2 &&
         recurrentOverflow(e->getAggregateOperand());
}
struct RecurrentAddress {
  const llvm::GlobalVariable *root;
  // A constant access covers just its bytes. A variable access covers
  // the whole allocation, even if the inferred range is a singleton.
  uint64_t start, size;
  bool variable;
};

// Each admitted pointer has a single root. Follow only GEPs all the way
// to a defined global, both before preparation and in the walked IR.
inline std::optional<RecurrentAddress>
recurrentGlobal(const llvm::Value *v, const llvm::DataLayout &dl,
                uint64_t bytes = 0, uint64_t align = 1) {
  uint64_t upper = 0;
  bool variable = false;
  while (auto *gep = llvm::dyn_cast<llvm::GEPOperator>(v)) {
    unsigned bits = dl.getIndexTypeSizeInBits(gep->getType());
    if (!bits || bits > 64 || bits != dl.getPointerSizeInBits() ||
        gep->getInRange() || !recurrentIntegerObject(gep->getSourceElementType()))
      return std::nullopt;
    uint64_t max = (uint64_t(1) << (bits - 1)) - 1;
    for (auto it = llvm::gep_type_begin(gep), end = llvm::gep_type_end(gep);
         it != end; ++it) {
      auto *index = it.getOperand();
      // Only SSA indices undergo the instruction audit. Reject hidden
      // constant expressions and undef just as for ordinary operands.
      if (!index->getType()->isIntegerTy() ||
          (llvm::isa<llvm::Constant>(index) && !llvm::isa<llvm::ConstantInt>(index)))
        return std::nullopt;
      uint64_t stride = dl.getTypeAllocSize(it.getIndexedType());
      // Use no instruction promises to justify an inbounds or nowrap
      // promise. The maximum must fit signed both before GEP sign
      // extension and after truncation to the target index width.
      auto known = llvm::computeKnownBits(index, dl, nullptr, nullptr, nullptr,
                                          /*UseInstrInfo=*/false);
      auto high = known.getMaxValue();
      if (known.hasConflict() || high.isNegative() || high.getActiveBits() >= bits)
        return std::nullopt;
      uint64_t n = high.getZExtValue();
      if (upper > max || (stride && n > (max - upper) / stride))
        return std::nullopt;
      // All contributions are nonnegative, so the final bound covers
      // every intermediate address. Every bit that can vary must leave
      // the same residue modulo the power-of-two access alignment.
      if (((n ^ known.getMinValue().getZExtValue()) * stride) % align)
        return std::nullopt;
      upper += n * stride;
      variable |= !llvm::isa<llvm::ConstantInt>(index);
    }
    v = gep->getPointerOperand();
  }
  auto *g = llvm::dyn_cast<llvm::GlobalVariable>(v);
  if (!g || g->getAddressSpace() || !g->hasInitializer() || g->isThreadLocal() ||
      g->isExternallyInitialized() ||
      !recurrentIntegerObject(g->getValueType()) ||
      !recurrentInitialiser(g->getInitializer()))
    return std::nullopt;
  uint64_t size = dl.getTypeAllocSize(g->getValueType());
  if (upper > size || bytes > size - upper ||
      g->getAlign().valueOrOne().value() < align || upper % align)
    return std::nullopt;
  return variable ? RecurrentAddress{g, 0, size, true}
                  : RecurrentAddress{g, upper, bytes, false};
}

inline std::optional<RecurrentAddress>
recurrentStore(const llvm::StoreInst &st, const llvm::DataLayout &dl) {
  auto *type = st.getValueOperand()->getType();
  if (!st.isSimple() || !type->isIntegerTy())
    return std::nullopt;
  auto address = recurrentGlobal(st.getPointerOperand(), dl, dl.getTypeStoreSize(type),
                                 st.getAlign().value());
  if (!address || address->root->isConstant())
    return std::nullopt;
  return address;
}
} // namespace vereda::ir
