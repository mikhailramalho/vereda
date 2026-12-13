// Stage ir: closed memory addresses for exact recurrent-state proofs.
#pragma once
#include "util/assert.h"
#include <cstdint>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GetElementPtrTypeIterator.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/IntrinsicInst.h>

namespace llvm { class DominatorTree; }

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
// Only the allocation, null check and private pointer spill need special
// treatment. Heap accesses go through the ordinary address and range audit.
struct RecurrentHeap {
  llvm::CallInst *allocation = nullptr;
  uint64_t size = 0;
  llvm::SmallPtrSet<const llvm::Instruction *, 8> special;
};
bool recurrentHeap(llvm::Function &f, const llvm::DominatorTree &dt,
                   RecurrentHeap &heap, bool prepared);

// Inclusive bounds on the starting offset. Only stack arrays admit masks.
struct RecurrentRange {
  uint64_t first = 0, last = 0;
};
const llvm::Value *recurrentAddress(const llvm::Value *v, const llvm::DataLayout &dl,
                                    uint64_t bytes = 0, uint64_t align = 1,
                                    RecurrentRange *range = nullptr,
                                    const RecurrentHeap *heap = nullptr);
bool recurrentArray(llvm::AllocaInst &a, const llvm::DominatorTree &dt, bool prepared);
bool recurrentArrayCall(llvm::CallInst &c, bool prepared);
} // namespace vereda::ir
