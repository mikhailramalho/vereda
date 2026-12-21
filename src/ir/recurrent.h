// Stage ir: the complete memory footprint for exact recurrent-state proofs.
#pragma once
#include "util/assert.h"
#include <cstdint>
#include <llvm/ADT/DenseMap.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GetElementPtrTypeIterator.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/IntrinsicInst.h>

namespace vereda::ir {
// Clang annotates a spilled _Bool load with range [0,2) and noundef.
// Those promises follow from whole-byte stores of defined Boolean values,
// provided the ordinary scalar-slot audit also proves initialization and
// lifetime. Do not extend this exception to escaping or aliased storage.
inline bool recurrentBooleanLoad(const llvm::Instruction &inst) {
  auto *load = llvm::dyn_cast<llvm::LoadInst>(&inst);
  auto *slot = load ? llvm::dyn_cast<llvm::AllocaInst>(load->getPointerOperand()) : nullptr;
  if (!slot || !load->isSimple() || !load->getType()->isIntegerTy(8) ||
      slot->getAllocatedType() != load->getType() || !slot->isStaticAlloca() ||
      !llvm::cast<llvm::ConstantInt>(slot->getArraySize())->isOne() ||
      inst.hasPoisonGeneratingFlags())
    return false;
  llvm::SmallVector<std::pair<unsigned, llvm::MDNode *>, 4> metadata;
  inst.getAllMetadata(metadata);
  for (auto [kind, node] : metadata) {
    if (kind == llvm::LLVMContext::MD_dbg || kind == llvm::LLVMContext::MD_tbaa)
      continue;
    if (kind == llvm::LLVMContext::MD_noundef && !node->getNumOperands())
      continue;
    if (kind != llvm::LLVMContext::MD_range || node->getNumOperands() != 2)
      return false;
    auto *lo = llvm::mdconst::dyn_extract<llvm::ConstantInt>(node->getOperand(0));
    auto *hi = llvm::mdconst::dyn_extract<llvm::ConstantInt>(node->getOperand(1));
    if (!lo || !hi || !lo->getType()->isIntegerTy(8) || hi->getType() != lo->getType() ||
        !lo->isZero() || hi->getZExtValue() != 2)
      return false;
  }
  for (const llvm::User *user : slot->users()) {
    if (auto *read = llvm::dyn_cast<llvm::LoadInst>(user)) {
      if (read->getType() != load->getType() || !read->isSimple())
        return false;
    } else if (auto *write = llvm::dyn_cast<llvm::StoreInst>(user)) {
      if (write->getPointerOperand() != slot || !write->isSimple())
        return false;
      auto *constant = llvm::dyn_cast<llvm::ConstantInt>(write->getValueOperand());
      auto *extend = llvm::dyn_cast<llvm::ZExtInst>(write->getValueOperand());
      if (!(constant && constant->getType()->isIntegerTy(8) &&
            (constant->isZero() || constant->isOne())) &&
          !(extend && extend->getType()->isIntegerTy(8) &&
            extend->getOperand(0)->getType()->isIntegerTy(1)))
        return false;
    } else if (auto *marker = llvm::dyn_cast<llvm::IntrinsicInst>(user);
               !marker || !marker->isLifetimeStartOrEnd())
      return false;
  }
  return true;
}

// For every dividend, exclude division by zero and signed MIN / -1.
// Exact division can produce poison even with a safe divisor.
inline bool recurrentDivision(const llvm::Instruction &inst) {
  auto *d = llvm::dyn_cast<llvm::ConstantInt>(inst.getOperand(1));
  if (!d || d->isZero())
    return false;
  if (inst.getOpcode() == llvm::Instruction::URem)
    return true;
  if (inst.getOpcode() == llvm::Instruction::SRem)
    return !d->isMinusOne();
  return !inst.isExact() &&
         (inst.getOpcode() == llvm::Instruction::UDiv || !d->isMinusOne());
}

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
// Half-open union of the bytes an instruction may access at one root.
struct RecurrentRange {
  const llvm::Value *root;
  uint64_t begin, end;
};
using RecurrentMemory =
    llvm::DenseMap<const llvm::Instruction *, llvm::SmallVector<RecurrentRange, 2>>;

// Both the original input and the prepared program must have a complete
// access plan. Callers have already ruled out recursion and unknown effects.
bool recurrentMemory(llvm::Function &entry, const llvm::DenseMap<llvm::Function *, bool> &functions,
                     bool prepared, RecurrentMemory &plan);
bool recurrentAllocation(const llvm::CallInst &c);
bool recurrentAllocationABI(llvm::CallInst &c, bool prepared);
bool recurrentArrayCall(llvm::CallInst &c, bool prepared);
} // namespace vereda::ir
