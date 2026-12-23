// Stage ir: the integers that can hold the address of an object.
#pragma once
#include "ir/callee.h"
#include <llvm/ADT/DenseSet.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <optional>

namespace vereda::ir {

// Integers computed from a pointer, whatever the arithmetic between: the
// leak check tests the address an integer in memory holds, so a value that
// is no address after all only costs that test. A load is not followed from
// the store: its caller adds it where the memory read can hold an address.
class AddressIntegers {
public:
  explicit AddressIntegers(const llvm::Module &m) {
    for (const llvm::Function &f : m)
      for (const llvm::Instruction &i : llvm::instructions(f))
        if (llvm::isa<llvm::PtrToIntInst, llvm::PtrToAddrInst>(i) &&
            !llvm::isa<llvm::AllocaInst, llvm::GlobalValue>(
                llvm::getUnderlyingObject(i.getOperand(0))))
          add(&i);
  }

  bool contains(const llvm::Value *v) const { return held.contains(v); }

  // Adds v and every integer computed from it, through calls and returns.
  void add(const llvm::Value *root) {
    llvm::SmallVector<const llvm::Value *, 8> work;
    auto push = [&](const llvm::Value *v) {
      llvm::Type *ty = v->getType();
      if (!ty->isVoidTy() && !ty->isPointerTy() && !ty->isIntegerTy(1) && held.insert(v).second)
        work.push_back(v);
    };
    push(root);
    while (!work.empty())
      for (const llvm::Use &use : work.pop_back_val()->uses()) {
        auto *user = llvm::dyn_cast<llvm::Instruction>(use.getUser());
        if (!user)
          continue;
        if (llvm::isa<llvm::ReturnInst>(user)) {
          for (const llvm::User *u : user->getFunction()->users())
            if (auto *call = llvm::dyn_cast<llvm::CallBase>(u);
                call && calledFunction(*call) == user->getFunction())
              push(call);
          continue;
        }
        auto *call = llvm::dyn_cast<llvm::CallBase>(user);
        if (!call || llvm::isa<llvm::IntrinsicInst>(call)) {
          if (!user->mayReadFromMemory() && !isDistance(*user))
            push(user);
          continue;
        }
        const llvm::Function *callee = calledFunction(*call);
        if (callee && call->isArgOperand(&use) && call->getArgOperandNo(&use) < callee->arg_size())
          push(callee->getArg(call->getArgOperandNo(&use)));
      }
  }

  // Adds each read that could find an address, without knowing the memory:
  // every atomic update, and any load but one of a variable that is only loaded and stored to by name and
  // never receives a pointer or one of these integers.
  void addLoads(const llvm::Module &m) {
    struct Variable {
      llvm::SmallVector<const llvm::Value *, 4> loads, stored;
    };
    llvm::DenseMap<const llvm::Value *, std::optional<Variable>> variables;
    auto variable = [&](const llvm::Value *root) -> std::optional<Variable> {
      if (!llvm::isa<llvm::AllocaInst, llvm::GlobalVariable>(root))
        return std::nullopt;
      Variable v;
      llvm::SmallVector<const llvm::Value *, 8> work{root};
      while (!work.empty()) {
        const llvm::Value *p = work.pop_back_val();
        for (const llvm::User *u : p->users()) {
          auto *call = llvm::dyn_cast<llvm::CallBase>(u);
          const llvm::Function *callee = call ? calledFunction(*call) : nullptr;
          if (llvm::isa<llvm::GEPOperator>(u))
            work.push_back(u);
          else if (llvm::isa<llvm::LoadInst>(u))
            v.loads.push_back(u);
          else if (auto *s = llvm::dyn_cast<llvm::StoreInst>(u);
                   s && s->getValueOperand() != p)
            v.stored.push_back(s->getValueOperand());
          else if (!llvm::isa<llvm::ICmpInst, llvm::LifetimeIntrinsic, llvm::MemSetInst>(u) &&
                   !(callee && callee->isDeclaration() &&
                     callee->getName().starts_with("__vereda_")))
            return std::nullopt;
        }
      }
      return v;
    };
    for (const llvm::Function &f : m)
      for (const llvm::Instruction &i : llvm::instructions(f))
        if (auto *l = llvm::dyn_cast<llvm::LoadInst>(&i)) {
          const llvm::Value *root = llvm::getUnderlyingObject(l->getPointerOperand(), 0);
          auto [it, inserted] = variables.try_emplace(root);
          if (inserted)
            it->second = variable(root);
          if (!it->second)
            add(l);
        } else if (llvm::isa<llvm::AtomicRMWInst, llvm::AtomicCmpXchgInst>(&i)) {
          add(&i);
        }
    for (bool changed = true; changed;) {
      changed = false;
      for (auto &[root, v] : variables)
        if (v && llvm::any_of(v->stored, [&](const llvm::Value *x) {
              return x->getType()->isPointerTy() || contains(x);
            })) {
          for (const llvm::Value *l : v->loads)
            add(l);
          v.reset();
          changed = true;
        }
    }
  }

private:
  // The difference of two pointers is an offset. Adding it to a pointer
  // again gives an address, found from that pointer's own conversion.
  static bool isDistance(const llvm::Instruction &i) {
    return i.getOpcode() == llvm::Instruction::Sub &&
           llvm::all_of(i.operands(), [](const llvm::Value *v) {
             auto *c = llvm::dyn_cast<llvm::CastInst>(v);
             return llvm::isa_and_nonnull<llvm::PtrToIntInst, llvm::PtrToAddrInst>(c) &&
                    !llvm::isa<llvm::IntToPtrInst, llvm::Constant>(
                        llvm::getUnderlyingObject(c->getOperand(0), 0));
           });
  }

  llvm::DenseSet<const llvm::Value *> held;
};

} // namespace vereda::ir
