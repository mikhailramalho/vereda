#include "ir/threads.h"
#include "ir/callee.h"
#include "ir/mutex.h"
#include <functional>
#include <llvm/ADT/StringSwitch.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>

using namespace llvm;

namespace vereda::ir {

SyncOp syncOp(StringRef name) {
  if (!name.starts_with("pthread_") && !name.starts_with("__VERIFIER_atomic_") &&
      !name.starts_with("__vereda_") &&
      !name.starts_with("mtx_") && !name.starts_with("cnd_"))
    return SyncOp::None;
  return StringSwitch<SyncOp>(name)
      .Case("pthread_create", SyncOp::Create)
      .Case("pthread_join", SyncOp::Join)
      .Case("pthread_detach", SyncOp::Detach)
      .Case("pthread_self", SyncOp::Self)
      .Case("pthread_exit", SyncOp::Exit)
      .Case("pthread_once", SyncOp::Once)
      .Case("pthread_mutex_init", SyncOp::MutexInit)
      .Case("pthread_mutex_lock", SyncOp::MutexLock)
      .Case("pthread_mutex_unlock", SyncOp::MutexUnlock)
      .Case("pthread_mutex_trylock", SyncOp::MutexTrylock)
      .Case("pthread_mutex_destroy", SyncOp::MutexDestroy)
      .Case("pthread_mutexattr_init", SyncOp::AttrInit)
      .Case("pthread_mutexattr_settype", SyncOp::AttrSettype)
      .Case("pthread_mutexattr_gettype", SyncOp::AttrGettype)
      .Case("pthread_mutexattr_destroy", SyncOp::AttrDestroy)
      .Case("pthread_cond_init", SyncOp::CondInit)
      .Case("pthread_cond_signal", SyncOp::CondSignal)
      .Case("pthread_cond_broadcast", SyncOp::CondBroadcast)
      .Case("pthread_cond_destroy", SyncOp::CondDestroy)
      .Case("pthread_cond_wait", SyncOp::CondWait)
      .Case("pthread_cond_timedwait", SyncOp::CondTimedwait)
      .Case("pthread_barrier_init", SyncOp::BarrierInit)
      .Case("pthread_barrier_wait", SyncOp::BarrierWait)
      .Case("pthread_barrier_destroy", SyncOp::BarrierDestroy)
      .Case("pthread_rwlock_rdlock", SyncOp::RWRdlock)
      .Case("pthread_rwlock_wrlock", SyncOp::RWWrlock)
      .Case("pthread_rwlock_unlock", SyncOp::RWUnlock)
      .Case("pthread_attr_init", SyncOp::ThreadAttrInit)
      .Case("pthread_attr_destroy", SyncOp::ThreadAttrDestroy)
      .Case("pthread_attr_setdetachstate", SyncOp::ThreadAttrSetdetachstate)
      .Case("pthread_attr_setscope", SyncOp::ThreadAttrSetscope)
      .Case("pthread_attr_setinheritsched", SyncOp::ThreadAttrSetinheritsched)
      .Case("pthread_attr_getstacksize", SyncOp::ThreadAttrGetstacksize)
      .Case("pthread_attr_setstacksize", SyncOp::ThreadAttrSetstacksize)
      .Case("pthread_key_create", SyncOp::KeyCreate)
      .Case("pthread_key_delete", SyncOp::KeyDelete)
      .Case("pthread_getspecific", SyncOp::Getspecific)
      .Case("pthread_setspecific", SyncOp::Setspecific)
      .Case("__VERIFIER_atomic_begin", SyncOp::AtomicBegin)
      .Case("__VERIFIER_atomic_end", SyncOp::AtomicEnd)
      .Case("__vereda_sync_cond_check", SyncOp::CondCheck)
      .Case("__vereda_sync_cond_resume", SyncOp::CondResume)
      .Case("__vereda_sync_cond_timeout", SyncOp::CondTimeout)
      .Case("__vereda_mutex_init", SyncOp::ModelMutexInit)
      .Cases({"mtx_init", "mtx_lock", "mtx_trylock", "mtx_timedlock", "mtx_unlock",
             "mtx_destroy"}, SyncOp::C11Mutex)
      .Cases({"cnd_init", "cnd_wait", "cnd_timedwait", "cnd_signal", "cnd_broadcast",
             "cnd_destroy"}, SyncOp::C11Cond)
      .Default(SyncOp::None);
}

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
  // Even without a mutex, a condition can be initialised, signalled,
  // destroyed or accessed after destruction. Follow C11 adapters through
  // their calls to pthread functions and retain unknown family members.
  return any_of(module, [](const Function &f) {
    if (!f.isDeclaration() || f.use_empty()) return false;
    StringRef n = f.getName();
    SyncOp op = syncOp(n);
    return n.starts_with("pthread_mutex_") || n.starts_with("pthread_mutexattr_") ||
           n.starts_with("pthread_cond_") || n.starts_with("__vereda_sync_cond_") ||
           op == SyncOp::ModelMutexInit || op == SyncOp::C11Cond || op == SyncOp::C11Mutex;
  });
}

bool usesSynchronization(const llvm::Module &module) {
  // A barrier can block a structural termination proof. Its sequential
  // model stores the count in memory and needs no mutex ledger.
  auto *block = module.getFunction("__vereda_sync_barrier_block");
  return (block && block->isDeclaration() && !block->use_empty()) || needsMutexLedger(module);
}


// Prove ownership and object lifetimes on every CFG edge before removing
// calls. No waiter can observe a notification on this closed single thread.
bool eraseTotalSynchronization(Function &f, bool conditionsOnly) {
  enum Status : unsigned { Free = 1, Held = 2, Fresh = 4, Live = 8, Dead = 16, Expired = 32 };
  using State = SmallVector<unsigned, 4>;
  State initial;
  DenseMap<Value *, unsigned> slots;
  SmallPtrSet<CallBase *, 16> calls;
  auto add = [&](Value *root, Status state) {
    if (slots.try_emplace(root, initial.size()).second)
      initial.push_back(state);
  };
  // A global POSIX condition can start with the static initializer.
  // Automatic storage and attributes always need explicit initialization.
  auto storage = [&](Value *v, StringRef family) {
    if (auto *a = dyn_cast<AllocaInst>(v)) {
      if (!a->isStaticAlloca() || a->isArrayAllocation() ||
          !namedSyncType(a->getAllocatedType(), family) || c11SyncType(a->getAllocatedType()))
        return false;
      add(a, Dead);
      return true;
    }
    auto *g = dyn_cast<GlobalVariable>(v);
    if (!g || g->isConstant() || !g->hasInitializer() || !g->getInitializer()->isNullValue() ||
        g->isThreadLocal() || g->isExternallyInitialized() ||
        !namedSyncType(g->getValueType(), family) || c11SyncType(g->getValueType()))
      return false;
    add(g, family == "pthread_cond_t" ? Fresh : Dead);
    return true;
  };
  for (Instruction &i : instructions(f)) {
    auto *c = dyn_cast<CallBase>(&i);
    if (!c) continue;
    auto *callee = calledFunction(*c);
    if (!callee || !isa<CallInst>(c)) return false;
    StringRef n = callee->getName();
    SyncOp op = syncOp(n);
    bool attr = n == "pthread_condattr_init" || n == "pthread_condattr_destroy";
    bool mutex = op == SyncOp::MutexLock || op == SyncOp::MutexUnlock || op == SyncOp::MutexTrylock;
    if (mutex || condLifecycle(op) || attr) {
      unsigned arity = op == SyncOp::CondInit ? 2 : 1;
      if (!callee->isDeclaration() || callee->isVarArg() || callee->arg_size() != arity ||
          c->arg_size() != arity || !c->getType()->isIntegerTy(32) ||
          c->getFunctionType() != callee->getFunctionType() || c->hasOperandBundles() ||
          c->getCallingConv() != CallingConv::C || callee->getCallingConv() != CallingConv::C)
        return false;
      Value *v = c->getArgOperand(0);
      if (mutex) {
        auto *g = dyn_cast<GlobalVariable>(v->stripPointerCasts());
        if (conditionsOnly || !g || !defaultMutex(*g)) return false;
        add(g, Free);
      } else if (attr) {
        // Only default attributes with no observed implementation status.
        if (!c->use_empty() || !storage(v, "pthread_condattr_t")) return false;
      } else {
        if (!storage(v, "pthread_cond_t")) return false;
        if (op == SyncOp::CondInit && !isa<ConstantPointerNull>(c->getArgOperand(1)) &&
            !storage(c->getArgOperand(1), "pthread_condattr_t"))
          return false;
      }
      calls.insert(c);
    } else if (!((n.starts_with("__VERIFIER_nondet_") && callee->isDeclaration() &&
                  c->arg_empty() && c->getType()->isIntegerTy()) ||
                 (n == "__vereda_uninitialised" && callee->isDeclaration()) ||
                 n == "__VERIFIER_assume" || endsProcess(n) || reportsError(n, c->arg_size()) ||
                 (callee->isIntrinsic() && !n.starts_with("llvm.mem") &&
                  !n.starts_with("llvm.sideeffect")))) {
      return false;
    }
  }
  // nondetLocals seeds small automatic records before their first use.
  // This store stays in the program and cannot touch a live protocol.
  auto seed = [&](User *u) {
    auto *store = dyn_cast<StoreInst>(u);
    if (!store || !store->isSimple() || store->getParent() != &f.getEntryBlock() ||
        !isa<AllocaInst>(getUnderlyingObject(store->getPointerOperand())))
      return false;
    auto *v = dyn_cast<Instruction>(store->getValueOperand());
    return v && v->getMetadata("vereda.uninitialised");
  };
  // A reconstructed pointer could alias an opaque object without an SSA
  // use of the object. Require closed memory roots as well as direct uses.
  for (Instruction &i : instructions(f)) {
    Value *pointer = nullptr;
    if (auto *v = dyn_cast<LoadInst>(&i)) pointer = v->getPointerOperand();
    if (auto *v = dyn_cast<StoreInst>(&i)) pointer = v->getPointerOperand();
    if (auto *v = dyn_cast<AtomicRMWInst>(&i)) pointer = v->getPointerOperand();
    if (auto *v = dyn_cast<AtomicCmpXchgInst>(&i)) pointer = v->getPointerOperand();
    if (pointer) {
      auto *root = getUnderlyingObject(pointer);
      if (!isa<GlobalVariable, AllocaInst>(root) || (slots.contains(root) && !seed(&i)))
        return false;
    }
  }
  for (auto [root, slot] : slots)
    for (User *u : root->users()) {
      if (seed(u)) continue;
      if (auto *gep = dyn_cast<GetElementPtrInst>(u); gep && all_of(gep->users(), seed))
        continue;
      auto *c = dyn_cast<CallBase>(u);
      if (!c || c->getFunction() != &f) return false;
      if (calls.contains(c)) continue;
      if (!isa<AllocaInst>(root)) return false;
      if (c->getIntrinsicID() == Intrinsic::lifetime_start)
        initial[slot] = Expired;
      else if (c->getIntrinsicID() != Intrinsic::lifetime_end &&
               calledFunction(*c)->getName() != "__vereda_uninitialised")
        return false;
    }
  DenseMap<BasicBlock *, State> inputs;
  inputs[&f.getEntryBlock()] = initial;
  SmallVector<BasicBlock *, 16> work{&f.getEntryBlock()};
  DenseMap<CallBase *, unsigned> results;
  while (!work.empty()) {
    auto *b = work.pop_back_val();
    State state = inputs[b];
    for (Instruction &i : *b) {
      if (auto *store = dyn_cast<StoreInst>(&i); store && seed(store))
        if (auto it = slots.find(getUnderlyingObject(store->getPointerOperand())); it != slots.end() &&
            (state[it->second] & Live))
          return false;
      auto *c = dyn_cast<CallBase>(&i);
      if (!c) continue;
      if (!calls.contains(c)) {
        if (isa<LifetimeIntrinsic>(c))
          if (auto it = slots.find(c->getArgOperand(0)); it != slots.end())
            state[it->second] = c->getIntrinsicID() == Intrinsic::lifetime_start ? Dead : Expired;
        continue;
      }
      unsigned &status = state[slots.lookup(c->getArgOperand(0)->stripPointerCasts())];
      StringRef name = calledFunction(*c)->getName();
      SyncOp op = syncOp(name);
      results[c] = 0;
      if (op == SyncOp::CondInit) {
        // A zero-initialized POSIX global may see its first explicit init
        // or a first use as a static condition. Either commits its role.
        if (status & ~(Fresh | Dead)) return false;
        Value *attr = c->getArgOperand(1);
        if (!isa<ConstantPointerNull>(attr) && state[slots.lookup(attr)] != Live) return false;
        status = Live;
      } else if (condLifecycle(op)) {
        if (status & ~(Fresh | Live)) return false;
        status = op == SyncOp::CondDestroy ? Dead : Live;
      } else if (name.starts_with("pthread_condattr_")) {
        bool init = name == "pthread_condattr_init";
        if (status != (init ? Dead : Live)) return false;
        status = init ? Live : Dead;
      } else {
        if (op == SyncOp::MutexLock && status != Free) return false;
        if (op == SyncOp::MutexUnlock && status != Held) return false;
        if (status != Free && status != Held) return false;
        results[c] = op == SyncOp::MutexTrylock && status == Held ? 16 : 0;
        status = op == SyncOp::MutexUnlock ? Free : Held;
      }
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
