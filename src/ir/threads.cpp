#include "ir/threads.h"
#include "ir/callee.h"
#include "ir/mutex.h"
#include <functional>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>

using namespace llvm;

namespace vereda::ir {

// A linked model may use ordinary threaded accesses when its transitive body
// has no hidden mutable state. Check constants recursively: a constant pointer
// table can still expose a mutable global. Unknown calls fail closed.
bool argumentMemoryModel(const Function &root) {
  SmallPtrSet<const Function *, 32> functions;
  SmallPtrSet<const Constant *, 32> constants;
  std::function<bool(const Constant *)> constant = [&](const Constant *c) {
    if (!constants.insert(c).second)
      return true;
    if (auto *g = dyn_cast<GlobalVariable>(c)) {
      if (!g->isConstant() || !g->hasInitializer() || g->isExternallyInitialized())
        return false;
      return constant(g->getInitializer());
    }
    if (isa<GlobalValue>(c))
      return false;
    for (const Use &u : c->operands())
      if (auto *nested = dyn_cast<Constant>(u.get()); nested && !constant(nested))
        return false;
    return true;
  };
  std::function<bool(const Function &)> visit = [&](const Function &f) {
    if (!functions.insert(&f).second)
      return true;
    if (f.isDeclaration())
      return f.isIntrinsic() || f.getName().starts_with("__vereda_check_") ||
             f.getName() == "__VERIFIER_assume" ||
             is_contained<StringRef>({"malloc", "calloc", "__vereda_library_held"}, f.getName()) ||
             (f.getName().starts_with("__VERIFIER_nondet_") && f.arg_empty());
    if (!f.getMetadata("vereda.linked.model"))
      return false;
    for (const Instruction &i : instructions(f)) {
      if (auto *call = dyn_cast<CallBase>(&i)) {
        auto *callee = calledFunction(*call);
        if (!callee || !visit(*callee))
          return false;
      }
      for (const Use &u : i.operands()) {
        if (isa<Function>(u.get()) && isa<CallBase>(i) &&
            &u == &cast<CallBase>(i).getCalledOperandUse())
          continue;
        if (auto *c = dyn_cast<Constant>(u.get()); c && !constant(c))
          return false;
      }
    }
    return true;
  };
  return visit(root);
}

bool needsMutexLedger(const llvm::Module &module) {
  // A single thread still needs the synchronization ledger for mutex calls.
  return any_of(module, [](const Function &f) {
    return f.isDeclaration() && !f.use_empty() &&
           (f.getName().starts_with("pthread_mutex_") ||
            f.getName().starts_with("pthread_mutexattr_") ||
            f.getName() == "__vereda_mutex_init");
  });
}

bool usesSynchronization(const llvm::Module &module) {
  // A barrier can block a structural termination proof. Its sequential
  // model stores the count in memory and needs no mutex ledger.
  auto *block = module.getFunction("__vereda_sync_barrier_block");
  return (block && block->isDeclaration() && !block->use_empty()) || needsMutexLedger(module);
}


// A finite dataflow proof of free/held ownership on every CFG edge. Refuse
// aliases, callbacks and any raw access to the opaque objects. This is used
// only on a certified scalar proof copy; other walks retain the full model.
bool eraseTotalSynchronization(Function &f) {
  SmallVector<GlobalVariable *, 4> mutexes;
  SmallVector<CallBase *, 16> calls;
  for (Instruction &i : instructions(f)) {
    auto *c = dyn_cast<CallBase>(&i);
    if (!c) continue;
    auto *callee = calledFunction(*c);
    if (!callee || !isa<CallInst>(c)) return false;
    StringRef n = callee->getName();
    if (is_contained<StringRef>({"pthread_mutex_lock", "pthread_mutex_unlock",
                                 "pthread_mutex_trylock"}, n)) {
      if (!callee->isDeclaration() || callee->isVarArg() || callee->arg_size() != 1 ||
          c->arg_size() != 1 || !c->getType()->isIntegerTy(32) ||
          c->getFunctionType() != callee->getFunctionType() || c->hasOperandBundles() ||
          c->getCallingConv() != CallingConv::C || callee->getCallingConv() != CallingConv::C)
        return false;
      auto *g = dyn_cast<GlobalVariable>(c->getArgOperand(0)->stripPointerCasts());
      if (!g || g->isConstant() || !defaultMutex(*g)) return false;
      if (!is_contained(mutexes, g)) mutexes.push_back(g);
      calls.push_back(c);
    } else if (!((n.starts_with("__VERIFIER_nondet_") && callee->isDeclaration() &&
                  c->arg_empty() && c->getType()->isIntegerTy()) ||
                 is_contained<StringRef>({"__VERIFIER_assume", "reach_error", "__VERIFIER_error",
                     "__assert_fail", "__assert_rtn", "abort", "exit", "_Exit", "_exit", "quick_exit"}, n) ||
                 (callee->isIntrinsic() && !n.starts_with("llvm.mem") &&
                  !n.starts_with("llvm.sideeffect")))) {
      return false;
    }
  }
  // A pointer reconstructed from arbitrary input could alias an opaque
  // mutex without an SSA use of its global. Require closed memory roots.
  for (Instruction &i : instructions(f)) {
    Value *pointer = nullptr;
    if (auto *v = dyn_cast<LoadInst>(&i)) pointer = v->getPointerOperand();
    if (auto *v = dyn_cast<StoreInst>(&i)) pointer = v->getPointerOperand();
    if (auto *v = dyn_cast<AtomicRMWInst>(&i)) pointer = v->getPointerOperand();
    if (auto *v = dyn_cast<AtomicCmpXchgInst>(&i)) pointer = v->getPointerOperand();
    if (pointer) {
      auto *root = getUnderlyingObject(pointer);
      if (!isa<GlobalVariable, AllocaInst>(root)) return false;
      if (auto *g = dyn_cast<GlobalVariable>(root); g && is_contained(mutexes, g))
        return false;
    }
  }
  for (auto *g : mutexes)
    for (User *u : g->users()) {
      auto *c = dyn_cast<CallBase>(u);
      if (!c || c->getFunction() != &f || !is_contained(calls, c)) return false;
    }
  using State = SmallVector<unsigned, 4>;
  DenseMap<BasicBlock *, State> inputs;
  inputs[&f.getEntryBlock()] = State(mutexes.size(), 1); // free
  SmallVector<BasicBlock *, 16> work{&f.getEntryBlock()};
  DenseMap<CallBase *, unsigned> results;
  while (!work.empty()) {
    auto *b = work.pop_back_val();
    State state = inputs[b];
    for (Instruction &i : *b) {
      auto *c = dyn_cast<CallBase>(&i);
      if (!c || !is_contained(calls, c)) continue;
      auto *g = cast<GlobalVariable>(c->getArgOperand(0)->stripPointerCasts());
      unsigned slot = find(mutexes, g) - mutexes.begin();
      unsigned old = state[slot];
      StringRef n = calledFunction(*c)->getName();
      if (n == "pthread_mutex_lock" && old != 1) return false;
      if (n == "pthread_mutex_unlock" && old != 2) return false;
      if (old != 1 && old != 2) return false;
      results[c] = n == "pthread_mutex_trylock" && old == 2 ? 16 : 0;
      state[slot] = n == "pthread_mutex_unlock" ? 1 : 2;
    }
    // A certified result can make one ownership edge infeasible, such as
    // the failure arm of a trylock on a free mutex.
    BasicBlock *only = nullptr;
    if (auto *branch = dyn_cast<CondBrInst>(b->getTerminator()))
      if (auto *cmp = dyn_cast<ICmpInst>(branch->getCondition())) {
        auto constant = [&](Value *v) -> ConstantInt * {
          if (auto *call = dyn_cast<CallBase>(v); call && results.contains(call))
            return cast<ConstantInt>(ConstantInt::get(call->getType(), results.lookup(call)));
          return dyn_cast<ConstantInt>(v);
        };
        if (auto *left = constant(cmp->getOperand(0)), *right = constant(cmp->getOperand(1)); left && right)
          only = branch->getSuccessor(ICmpInst::compare(
              left->getValue(), right->getValue(), cmp->getPredicate()) ? 0 : 1);
      }
    for (BasicBlock *next : successors(b)) {
      if (only && next != only) continue;
      auto [it, fresh] = inputs.try_emplace(next, state);
      bool changed = fresh;
      if (!fresh)
        for (unsigned j = 0; j < state.size(); ++j) {
          unsigned joined = it->second[j] | state[j];
          changed |= joined != it->second[j];
          it->second[j] = joined;
        }
      if (changed) work.push_back(next);
    }
  }
  for (auto *c : calls) {
    // Unreachable calls cannot invalidate totality or contribute a result.
    unsigned result = results.lookup(c);
    c->replaceAllUsesWith(ConstantInt::get(c->getType(), result));
    c->eraseFromParent();
  }
  return true;
}
} // namespace vereda::ir
