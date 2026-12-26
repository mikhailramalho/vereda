// Stage ir: eligibility checks for recurrence and termination proofs.
#pragma once
#include "ir/callee.h"
#include <cstdint>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/GetElementPtrTypeIterator.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/IntrinsicInst.h>

namespace llvm {
class DominatorTree;
}

namespace vereda::ir {
// Why and where the last recurrent-state audit refused, for its diagnostic.
struct RecurrentRefusal {
  const char *why = nullptr;
  const llvm::Instruction *site = nullptr;
};
inline thread_local RecurrentRefusal recurrentRefusal;
inline bool recurrentRefuse(const char *why, const llvm::Instruction *site = nullptr) {
  recurrentRefusal = {why, site};
  return false;
}
// Clang annotates a _Bool load with range [0,2) and noundef. Those promises
// follow from whole-byte stores of defined Boolean values: for a local,
// provided the ordinary scalar-slot audit also proves initialization and
// lifetime; for a global, whose initialiser is such a value too, because
// every use of it in the program is one of these loads and stores. Do not
// extend this exception to escaping or aliased storage.
inline bool recurrentBooleanLoad(const llvm::Instruction &inst) {
  auto *load = llvm::dyn_cast<llvm::LoadInst>(&inst);
  const llvm::Value *slot = load ? load->getPointerOperand() : nullptr;
  auto *local = llvm::dyn_cast_or_null<llvm::AllocaInst>(slot);
  auto *global = llvm::dyn_cast_or_null<llvm::GlobalVariable>(slot);
  if (!load || !load->isSimple() || !load->getType()->isIntegerTy(8) ||
      inst.hasPoisonGeneratingFlags())
    return false;
  if (local) {
    if (local->getAllocatedType() != load->getType() || !local->isStaticAlloca() ||
        !llvm::cast<llvm::ConstantInt>(local->getArraySize())->isOne())
      return false;
  } else {
    auto *start = global && global->hasDefinitiveInitializer()
                      ? llvm::dyn_cast<llvm::ConstantInt>(global->getInitializer())
                      : nullptr;
    if (!start || start->getType() != load->getType() || start->getValue().ugt(1) ||
        global->isThreadLocal() || global->isExternallyInitialized())
      return false;
  }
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

// The two register-only proofs require scalar integer SSA. The recurrent
// memory audits have their own rules for operands and comparisons.
inline bool integerSSAOperands(const llvm::Instruction &inst) {
  if (!inst.getType()->isVoidTy() && !inst.getType()->isIntegerTy())
    return false;
  for (const llvm::Value *v : inst.operands())
    if (!llvm::isa<llvm::Instruction, llvm::Argument, llvm::ConstantInt,
                   llvm::BasicBlock, llvm::Function>(v))
      return false;
  return !llvm::isa<llvm::ICmpInst>(inst) || inst.getOperand(0)->getType()->isIntegerTy();
}

// Shared opcode subset. Callers audit poison promises separately and
// decide which calls, comparisons, divisions and memory accesses to admit.
inline bool totalIntegerOpcode(const llvm::Instruction &inst) {
  using llvm::Instruction;
  switch (inst.getOpcode()) {
  case Instruction::PHI: case Instruction::Add: case Instruction::Sub:
  case Instruction::Mul: case Instruction::And: case Instruction::Or:
  case Instruction::Xor: case Instruction::Select: case Instruction::Trunc:
  case Instruction::ZExt: case Instruction::SExt:
  case Instruction::CondBr: case Instruction::UncondBr: case Instruction::Ret:
    return true;
  case Instruction::Shl: case Instruction::LShr: case Instruction::AShr: {
    auto *count = llvm::dyn_cast<llvm::ConstantInt>(inst.getOperand(1));
    return count && count->getValue().ult(inst.getType()->getIntegerBitWidth());
  }
  default:
    return false;
  }
}

// A signed divisor must also exclude MIN / -1 for arbitrary dividends.
inline bool totalDivisor(const llvm::Instruction &inst) {
  auto *d = llvm::dyn_cast<llvm::ConstantInt>(inst.getOperand(1));
  return d && !d->isZero() &&
         (inst.getOpcode() == llvm::Instruction::UDiv ||
          inst.getOpcode() == llvm::Instruction::URem || !d->isMinusOne());
}

inline bool recurrentOpcode(const llvm::Instruction &inst) {
  using llvm::Instruction;
  switch (inst.getOpcode()) {
  case Instruction::Switch:
    return true;
  case Instruction::Freeze:
    // The value itself: no admitted operation gives poison, and the audits
    // refuse a poison or undef constant as its operand.
    return true;
  case Instruction::UDiv: case Instruction::SDiv:
    // Exact division can produce poison even with a safe divisor.
    return !inst.isExact() && totalDivisor(inst);
  case Instruction::URem: case Instruction::SRem:
    return totalDivisor(inst);
  default:
    return totalIntegerOpcode(inst);
  }
}

// The recurrent audits check call operands and the declared return type.
// The proof copy and ranking impose additional ABI requirements.
inline bool nondetSignature(const llvm::CallBase &call, const llvm::Function &callee) {
  return callee.getName().starts_with("__VERIFIER_nondet_") && call.arg_empty() &&
         call.getType() == callee.getReturnType();
}

inline bool assumeSignature(const llvm::CallBase &call, const llvm::Function &callee) {
  return callee.getName() == "__VERIFIER_assume" && call.arg_size() == 1 &&
         call.getType()->isVoidTy() && call.getArgOperand(0)->getType()->isIntegerTy(32) &&
         !callee.isVarArg() && callee.arg_size() == 1 && callee.getReturnType()->isVoidTy() &&
         callee.getFunctionType()->getParamType(0)->isIntegerTy(32);
}

inline bool recurrentBuiltin(const llvm::CallInst &call, const llvm::Function &callee) {
  return (call.getType()->isIntegerTy() && nondetSignature(call, callee)) ||
         assumeSignature(call, callee);
}

inline bool plainCDeclaration(const llvm::CallBase &call, const llvm::Function &callee) {
  return llvm::isa<llvm::CallInst>(call) && callee.isDeclaration() &&
         !call.hasOperandBundles() && call.getCallingConv() == llvm::CallingConv::C &&
         callee.getCallingConv() == llvm::CallingConv::C;
}

inline bool recurrentIntegerObject(llvm::Type *ty) {
  if (ty->isIntegerTy())
    return true;
  auto *array = llvm::dyn_cast<llvm::ArrayType>(ty);
  return array && recurrentIntegerObject(array->getElementType());
}
// As above, or a struct of such objects.
inline bool recurrentRecord(llvm::Type *ty) {
  if (auto *array = llvm::dyn_cast<llvm::ArrayType>(ty))
    return recurrentRecord(array->getElementType());
  auto *record = llvm::dyn_cast<llvm::StructType>(ty);
  return record ? llvm::all_of(record->elements(), recurrentRecord) : ty->isIntegerTy();
}
// Whether a scalar local is only read, written and marked by name, so that
// promotion can replace it by the values it holds.
inline bool recurrentSlot(const llvm::AllocaInst &a) {
  llvm::Type *type = a.getAllocatedType();
  return (type->isIntegerTy() || type->isPointerTy()) && !a.isArrayAllocation() &&
         llvm::all_of(a.users(), [&](const llvm::User *u) {
           if (auto *ld = llvm::dyn_cast<llvm::LoadInst>(u))
             return ld->getType() == type;
           if (auto *st = llvm::dyn_cast<llvm::StoreInst>(u))
             return st->getPointerOperand() == &a && st->getValueOperand()->getType() == type;
           return llvm::isa<llvm::LifetimeIntrinsic>(u);
         });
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
  return f.isDeclaration() && (endsProcess(f.getName()) || isAssertFail(f.getName(), args));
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

// Input-only checks shared with IR preparation.
bool recurrentLocal(llvm::AllocaInst &a, const llvm::DominatorTree &dt, bool places);
bool canCheckOverflow(const llvm::Instruction &i);

struct RecurrentAudit {
  bool checkedArithmetic = false;
  bool places = false;
  bool induction = false;
  bool unreachCall = false;
  bool multiProperty = false;
  // The input search can restrict a path at the first refusal.
  const llvm::Instruction *site = nullptr;
  const llvm::CallInst *nestedAllocation = nullptr;
};

bool auditRecurrentProgram(llvm::Function &f, llvm::DenseMap<llvm::Function *, bool> &audited,
                           bool prepared, RecurrentAudit &audit);

// Both the original input and the prepared program must have a complete
// access plan. Callers have already ruled out recursion and unknown effects.
// With places, a local may also be a struct, or an integer whose address is
// taken; its contents are judged in memory.
bool recurrentMemory(llvm::Function &entry, const llvm::DenseMap<llvm::Function *, bool> &functions,
                     bool prepared, RecurrentMemory &plan, bool places = false);
// The values of an admitted program that can decide where a run goes: what a
// branch or an assumption tests, where a store writes, and all they come from.
// Every other operation is total, so nothing else can end a cycle.
llvm::DenseSet<const llvm::Value *>
recurrentDeciding(const llvm::DenseMap<llvm::Function *, bool> &functions,
                  const RecurrentMemory &plan);
// Prints the refusal once per stage ("input" or "prepared program").
void reportRecurrentRefusal(llvm::StringRef stage);
bool recurrentAllocation(const llvm::CallInst &c);
bool recurrentAllocationABI(llvm::CallInst &c, bool prepared);
bool recurrentArrayCall(llvm::CallInst &c, bool prepared);
} // namespace vereda::ir
