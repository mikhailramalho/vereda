// Stage analysis: replace interference with independent nondeterministic reads.
#include "analysis/thread_modular.h"
#include "analysis/andersen.h"
#include "ir/callee.h"
#include "ir/mutex.h"
#include "ir/sanitizer.h"
#include <llvm/IR/CFG.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/Transforms/Utils/BasicBlockUtils.h>
#include <set>
using namespace llvm;
namespace vereda::analysis {
static bool run(Function &entry, bool memorySafety, bool inspectOnly) {
  Module &m = *entry.getParent();
  if (!m.getModuleInlineAsm().empty() || m.getNamedGlobal("llvm.global_ctors") ||
      m.getNamedGlobal("llvm.global_dtors")) return false;
  // A sequential invocation cannot stand for a distinct TLS instance.
  for (const auto &g : m.globals())
    if (g.isThreadLocal() && !g.use_empty()) return false;
  if (!entry.getReturnType()->isIntegerTy())
    return false;
  SmallVector<Function *> functions{&entry};
  SmallPtrSet<Function *, 16> seen;
  SmallVector<CallInst *> creates, synchronization;
  SmallVector<LoadInst *> loads;
  SmallVector<StoreInst *> stores;
  // Replacing a synchronization operation is safe for this proof only
  // when its implicit accesses are to valid, whole, opaque objects.
  std::set<const Value *> opaque;
  auto storage = [&](Value *ptr, bool condition) {
    if (!ptr->getType()->isPointerTy()) return false;
    auto *g = dyn_cast<GlobalVariable>(ptr->stripPointerCasts());
    if (!g || !g->hasInitializer() || !g->getInitializer()->isNullValue() ||
        g->isConstant() || g->isThreadLocal() || g->isExternallyInitialized() ||
        g->getAddressSpace() || ir::usesC11Sync(m) ||
        !ir::globalMutex(*g, condition ? "pthread_cond_t" : "pthread_mutex_t"))
      return false;
    opaque.insert(g);
    return true;
  };
  SmallVector<AtomicRMWInst *> rmws;
  for (unsigned n = 0; n < functions.size(); ++n) {
    Function *f = functions[n];
    if (!seen.insert(f).second)
      continue;
    for (BasicBlock &b : *f) for (Instruction &i : b) {
      if (auto *l = dyn_cast<LoadInst>(&i)) loads.push_back(l);
      else if (auto *s = dyn_cast<StoreInst>(&i)) stores.push_back(s);
      else if (auto *r = dyn_cast<AtomicRMWInst>(&i)) rmws.push_back(r);
      else if (isa<AtomicCmpXchgInst, FenceInst>(i)) return false;
      else if (auto *c = dyn_cast<CallInst>(&i)) {
        Function *callee = ir::calledFunction(*c);
        if (!callee || callee == &entry || c->hasOperandBundles()) return false;
        for (unsigned a = 0; a < c->arg_size(); ++a)
          if (c->isByValArgument(a)) return false;
        StringRef name = callee->getName();
        if (name.starts_with("pthread_") && !ir::hasLibrarySemantics(*callee)) return false;
        if (name == "pthread_create") {
          if (f != &entry || c->arg_size() != 4 || !c->getType()->isIntegerTy(32) ||
              !c->getArgOperand(0)->getType()->isPointerTy() ||
              !c->getArgOperand(3)->getType()->isPointerTy() ||
              !isa<ConstantPointerNull>(c->getArgOperand(1))) return false;
          auto *worker = dyn_cast<Function>(c->getArgOperand(2)->stripPointerCasts());
          if (!worker || worker->isDeclaration() || worker->arg_size() != 1 ||
              !worker->getReturnType()->isPointerTy() ||
              !worker->getArg(0)->getType()->isPointerTy()) return false;
          creates.push_back(c);
          functions.push_back(worker);
        } else if (name == "__VERIFIER_atomic_begin" || name == "__VERIFIER_atomic_end") {
          // The abstraction already admits interference between every
          // pair of reads, including inside an atomic section.
          if (!callee->isDeclaration() || !c->arg_empty() || !c->getType()->isVoidTy())
            return false;
          synchronization.push_back(c);
        } else if (name == "pthread_join") {
          if (c->arg_size() != 2 || !isa<ConstantPointerNull>(c->getArgOperand(1)) ||
              !c->getType()->isIntegerTy(32))
            return false;
          synchronization.push_back(c);
        } else if (name.starts_with("pthread_mutex_") || name.starts_with("pthread_cond_")) {
          bool cond = name.starts_with("pthread_cond_");
          bool init = name == "pthread_mutex_init" || name == "pthread_cond_init";
          bool wait = name == "pthread_cond_wait" || name == "pthread_cond_timedwait";
          bool timed = name == "pthread_cond_timedwait";
          if (!init && !wait && !is_contained<StringRef>(
                  {"pthread_mutex_lock", "pthread_mutex_unlock", "pthread_mutex_trylock",
                   "pthread_cond_signal", "pthread_cond_broadcast", "pthread_cond_destroy"}, name))
            return false;
          // The deadline is a separate memory access. A safety proof
          // must retain that access and its checks in the full encoding.
          if ((timed && memorySafety) || !c->getType()->isIntegerTy(32) ||
              c->arg_size() != 1u + (init || wait) + timed ||
              (timed && !c->getArgOperand(2)->getType()->isPointerTy()) ||
              !storage(c->getArgOperand(0), cond) ||
              (wait && !storage(c->getArgOperand(1), false)) ||
              (init && !isa<ConstantPointerNull>(c->getArgOperand(1))))
            return false;
          synchronization.push_back(c);
        } else if (isa<MemIntrinsic>(c)) return false;
        else if (callee->isIntrinsic()) {
          if (name.starts_with("llvm.thread")) return false;
          if (c->mayReadOrWriteMemory() && !isa<LifetimeIntrinsic, AssumeInst>(c) &&
              callee->getIntrinsicID() != Intrinsic::trap &&
              callee->getIntrinsicID() != Intrinsic::ubsantrap) return false;
        } else if (name.starts_with("pthread_") || name.starts_with("__vereda_sync") ||
                   name == "free" || name == "realloc") return false;
        else if (callee->isDeclaration() && name.starts_with("__VERIFIER_nondet_") &&
                 (c->arg_size() != 0 || c->getType()->isVoidTy())) return false;
        else if (ir::hasLibrarySemantics(*callee) && ir::returnsFreshBlock(name)) {
          if (memorySafety) return false; // Memtrack is not thread-local.
          // Fresh allocations cannot invalidate existing objects. Free and
          // publication after spawn are refused separately.
        } else if (!callee->isDeclaration() && ir::hasLibrarySemantics(*callee)) return false;
        else if (!callee->isDeclaration()) functions.push_back(callee);
        else if (!name.starts_with("__VERIFIER_nondet_") &&
                 !name.starts_with("__vereda_check_") &&
                 name != "__vereda_uninitialised" && name != "__vereda_error_label" &&
                 !ir::isSanitizerReport(name) &&
                 name != "__VERIFIER_assert" && name != "__VERIFIER_assume" &&
                 !ir::endsProcess(name) && !ir::reportsError(name, c->arg_size())) return false;
      } else if (isa<InvokeInst, CallBrInst>(i)) return false;
    }
  }
  if (creates.empty()) return false;
  if (inspectOnly) return true;
  PointsTo pt(entry);
  if (!pt.valid()) return false;
  // PointsTo::escaped denotes escape to opaque code, not publication to
  // another thread. Only an address rooted directly in this invocation's
  // own alloca is private. Indirect stack accesses (including checks whose
  // original load was optimized away) refuse the lifetime abstraction.
  auto privateStack = [&](Value *ptr, Instruction *site) {
    auto targets = pt.targets(ptr);
    if (!targets.complete) return false;
    for (auto *obj : targets.objects)
      if (auto *a = dyn_cast<AllocaInst>(obj))
        if (getUnderlyingObject(ptr) != a ||
            a->getFunction() != site->getFunction()) return false;
    return true;
  };
  for (auto *l : loads) if (!privateStack(l->getPointerOperand(), l)) return false;
  auto preservesOpaqueStorage = [&](Value *ptr) {
    for (auto *obj : pt.targets(ptr).objects)
      if (opaque.contains(obj)) return false;
    return true;
  };
  for (auto *s : stores)
    if (!privateStack(s->getPointerOperand(), s) ||
        !preservesOpaqueStorage(s->getPointerOperand())) return false;
  for (auto *r : rmws)
    if (!privateStack(r->getPointerOperand(), r) ||
        !preservesOpaqueStorage(r->getPointerOperand())) return false;
  for (auto *f : seen) for (auto &b : *f) for (auto &i : b)
    if (auto *c = dyn_cast<CallInst>(&i)) {
      auto *callee = ir::calledFunction(*c);
      if (isa<LifetimeIntrinsic>(c) &&
          !isa<AllocaInst>(getUnderlyingObject(c->getArgOperand(0)))) return false;
      if (isa<LifetimeIntrinsic>(c) ||
          (callee && callee->getName().starts_with("__vereda_check_")))
        for (Value *arg : c->args())
          if (arg->getType()->isPointerTy() && !privateStack(arg, c)) return false;
    }
  // Every store in a worker may overlap another instance of that worker.
  // In main only stores reachable after a create can interfere. Reachability
  // also includes a later iteration of a spawn loop.
  // Calls were collected in instruction order. In a spawn block only
  // the suffix after its first create is concurrent, unless a path from
  // a create reaches the block on entry (including a loop backedge).
  DenseMap<BasicBlock *, Instruction *> first;
  SmallPtrSet<BasicBlock *, 16> after;
  SmallVector<BasicBlock *> work;
  auto enqueue = [&](BasicBlock *block) {
    for (auto *next : successors(block))
      if (after.insert(next).second)
        work.push_back(next);
  };
  for (auto *c : creates)
    if (first.try_emplace(c->getParent(), c).second)
      enqueue(c->getParent());
  while (!work.empty())
    enqueue(work.pop_back_val());
  auto concurrent = [&](Instruction *i) {
    auto *block = i->getParent();
    if (i->getFunction() != &entry || after.contains(block)) return true;
    auto *spawn = first.lookup(block);
    return spawn && spawn->comesBefore(i);
  };
  // Shared pointer cells must remain frozen, including through type-punned
  // integer writes. Keep their provenance for every dereference.
  std::set<const Value *> pointerCells;
  for (auto *s : stores)
    if (!s->getValueOperand()->getType()->isIntegerTy() &&
        !s->getValueOperand()->getType()->isFloatingPointTy()) {
      auto targets = pt.targets(s->getPointerOperand());
      if (!targets.complete) return false;
      pointerCells.insert(targets.objects.begin(), targets.objects.end());
    }
  for (const auto &g : m.globals())
    if (g.getValueType()->isPointerTy()) pointerCells.insert(&g);
  std::set<const Value *> written;
  // Thread creation writes its destination, and mutex operations may change
  // their opaque storage. Include these implicit writes before erasing calls.
  for (auto *c : creates) {
    if (!privateStack(c->getArgOperand(0), c) ||
        !preservesOpaqueStorage(c->getArgOperand(0))) return false;
    for (auto *obj : pt.targets(c->getArgOperand(0)).objects)
      if (!isa<AllocaInst>(obj)) written.insert(obj);
  }
  // A condition wait touches both the condition and its mutex. An
  // ordinary observation of either storage must see an arbitrary value.
  written.insert(opaque.begin(), opaque.end());
  for (auto *s : stores) {
    if (!concurrent(s)) continue;
    auto targets = pt.targets(s->getPointerOperand());
    if (!targets.complete) return false;
    for (auto *obj : targets.objects)
      if (auto *g = dyn_cast<GlobalVariable>(obj); g &&
          (g->isThreadLocal() || g->isExternallyInitialized() || !g->hasInitializer()))
        return false;
    for (auto *obj : targets.objects) {
      if (isa<AllocaInst>(obj)) continue;
      // Pointer publication and object lifetime changes require a separate
      // abstraction. Scalar interference does not change pointer provenance.
      if (s->getValueOperand()->getType()->isPointerTy()) return false;
      written.insert(obj);
    }
  }
  for (auto *r : rmws) {
    auto targets = pt.targets(r->getPointerOperand());
    if (!targets.complete || !r->getType()->isIntegerTy()) return false;
    for (auto *obj : targets.objects) {
      if (isa<AllocaInst>(obj)) continue;
      if (auto *g = dyn_cast<GlobalVariable>(obj); g &&
          (g->isThreadLocal() || g->isExternallyInitialized() || !g->hasInitializer()))
        return false;
      written.insert(obj);
    }
  }
  for (auto *obj : written) if (pointerCells.contains(obj)) return false;
  SmallVector<LoadInst *> havoc;
  for (auto *l : loads) {
    auto targets = pt.targets(l->getPointerOperand());
    if (!targets.complete) return false;
    for (auto *obj : targets.objects)
      if (auto *g = dyn_cast<GlobalVariable>(obj); g &&
          (g->isThreadLocal() || g->isExternallyInitialized() || !g->hasInitializer()))
        return false;
    bool affected = false;
    for (auto *obj : targets.objects)
      affected |= written.contains(obj) && (concurrent(l) || opaque.contains(obj));
    if (!affected) continue;
    if (!l->getType()->isIntegerTy() && !l->getType()->isFloatingPointTy()) return false;
    havoc.push_back(l);
  }
  unsigned serial = 0;
  auto nondet = [&](IRBuilder<> &b, Type *ty) {
    // Always create a fresh declaration: user definitions with the same
    // prefix are ordinary functions, not nondeterministic observations.
    auto *fn = Function::Create(FunctionType::get(ty, false),
        GlobalValue::ExternalLinkage,
        "__VERIFIER_nondet_interference_" + std::to_string(serial++), m);
    return b.CreateCall(fn);
  };
  for (auto *l : havoc) {
    IRBuilder<> b(l->getNextNode());
    auto *value = nondet(b, l->getType());
    value->setDebugLoc(l->getDebugLoc());
    // Keep the access, including its validity checks, even when its result
    // is unused. Only the value seen by this thread becomes unconstrained.
    l->setVolatile(true);
    l->replaceAllUsesWith(value);
  }
  for (auto *r : rmws) {
    bool affected = false;
    for (auto *obj : pt.targets(r->getPointerOperand()).objects)
      affected |= written.contains(obj) && (concurrent(r) || opaque.contains(obj));
    if (affected) {
      IRBuilder<> b(r->getNextNode());
      r->replaceAllUsesWith(nondet(b, r->getType()));
    }
  }
  for (auto *c : synchronization) {
    IRBuilder<> b(c);
    // Allow progress even if the actual caller blocks. Both possible
    // outcomes of a trylock remain reachable. Only proofs are consumed.
    if (!c->use_empty())
      c->replaceAllUsesWith(nondet(b, c->getType()));
    c->eraseFromParent();
  }
  for (auto *c : creates) {
    IRBuilder<> b(c);
    // At each dynamic spawn, nondeterministically check this worker in its
    // current initialization state or continue checking the main thread.
    Value *choose = nondet(b, b.getInt1Ty());
    Instruction *thenTerm = SplitBlockAndInsertIfThen(choose, c, false);
    IRBuilder<> worker(thenTerm);
    auto *fn = cast<Function>(c->getArgOperand(2)->stripPointerCasts());
    auto *invoke = worker.CreateCall(fn, {c->getArgOperand(3)});
    invoke->setCallingConv(fn->getCallingConv());
    worker.CreateRet(ConstantInt::get(entry.getReturnType(), 0));
    thenTerm->eraseFromParent();
    IRBuilder<> rest(c);
    // pthread_create writes the handle even on the main-only path. Keep
    // that access so invalid handle storage cannot disappear from the proof.
    auto *handleTy = m.getDataLayout().getIntPtrType(c->getContext());
    rest.CreateStore(nondet(rest, handleTy), c->getArgOperand(0));
    c->replaceAllUsesWith(nondet(rest, c->getType()));
    c->eraseFromParent();
  }
  return true;
}

bool maySequentializeThreads(Function &entry, bool memorySafety) {
  return run(entry, memorySafety, true);
}

bool sequentializeThreads(Function &entry, bool memorySafety) {
  return run(entry, memorySafety, false);
}
} // namespace vereda::analysis
