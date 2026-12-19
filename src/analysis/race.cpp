// Stage analysis: prove race freedom from thread lifetimes and protection at each access.
#include "analysis/race.h"
#include "ir/callee.h"
#include "ir/mutex.h"

#include <llvm/ADT/SCCIterator.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>

#include <map>
#include <optional>
#include <set>

using namespace llvm;

namespace vereda::analysis {
namespace {
struct Protection {
  std::set<GlobalVariable *> locks;
  unsigned depth = 0;
  bool operator==(const Protection &) const = default;
};

struct Access {
  // Null denotes the initial thread. Each spawn in a cycle can stand for
  // multiple concurrent executions, including at the same instruction.
  CallInst *spawn;
  Instruction *site;
  uint64_t begin, end;
  bool write, atomic;
  Protection protection;
};

class Proof {
  Function &entry;
  const DataLayout &dl;
  DominatorTree dom;
  SmallPtrSet<BasicBlock *, 16> repeated;
  SmallPtrSet<Function *, 8> active;
  std::map<GlobalVariable *, std::vector<Access>> accesses;
  std::set<GlobalVariable *> mutexes;
  std::map<CallInst *, CallInst *> joined;

  bool record(CallInst *spawn, Instruction *site, const Protection &state,
              Value *ptr, Type *type, bool write, bool atomic) {
    if (!ptr->getType()->isPointerTy() || (write && type->isPointerTy()))
      return false;
    int64_t offset;
    Value *base = GetPointerBaseWithConstantOffset(ptr, offset, dl);
    auto *g = dyn_cast<GlobalVariable>(base);
    auto *local = dyn_cast<AllocaInst>(base);
    if (offset < 0 || (!g && (!local || !local->isStaticAlloca())))
      return false;
    if (g && (!g->hasInitializer() || g->isThreadLocal() || g->isExternallyInitialized()))
      return false;
    auto size = g ? std::optional(dl.getTypeAllocSize(g->getValueType()))
                  : local->getAllocationSize(dl);
    TypeSize width = dl.getTypeStoreSize(type);
    if (!size || size->isScalable() || width.isScalable() || uint64_t(offset) > size->getFixedValue() ||
        width.getFixedValue() > size->getFixedValue() - offset)
      return false;
    if (g)
      accesses[g].push_back({spawn, site, uint64_t(offset), uint64_t(offset) + width.getFixedValue(),
                             write, atomic || state.depth != 0, state});
    return true;
  }

  // A direct load from private storage after its only create. Initial
  // stores before creation are harmless. Any other writer loses provenance.
  void noteJoin(CallInst &join) {
    auto *load = dyn_cast<LoadInst>(join.getArgOperand(0));
    if (!load || !load->getType()->isIntegerTy(dl.getPointerSizeInBits()))
      return;
    auto *slot = dyn_cast<AllocaInst>(load->getPointerOperand());
    if (!slot)
      return;
    CallInst *create = nullptr;
    for (User *u : slot->users()) {
      if (isa<LoadInst, StoreInst, LifetimeIntrinsic>(u))
        continue;
      auto *c = dyn_cast<CallInst>(u);
      if (create || !c || !ir::calledFunction(*c) ||
          ir::calledFunction(*c)->getName() != "pthread_create" ||
          repeated.contains(c->getParent()) || !dom.dominates(c, load))
        return;
      create = c;
    }
    if (!create)
      return;
    for (User *u : slot->users())
      if (isa<StoreInst, LifetimeIntrinsic>(u) &&
          isPotentiallyReachable(create, cast<Instruction>(u)) &&
          isPotentiallyReachable(cast<Instruction>(u), load))
        return;
    joined[create] = &join;
  }

  bool call(CallInst &c, CallInst *spawn, Instruction *outer, Protection &state) {
    Function *fn = ir::calledFunction(c);
    if (!fn)
      return false;
    // A by-value aggregate entails an implicit read at the call site.
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.isByValArgument(i))
        return false;
    if (isa<LifetimeIntrinsic>(c))
      return isa<AllocaInst>(getUnderlyingObject(c.getArgOperand(0)));
    StringRef name = fn->getName();
    if (!fn->isDeclaration())
      return !name.starts_with("pthread_") && scan(*fn, spawn, outer ? outer : &c, state);
    if (name.starts_with("pthread_") && name != "pthread_exit" && !c.getType()->isIntegerTy(32))
      return false;
    if (name == "pthread_create") {
      if (outer || spawn || c.arg_size() != 4 ||
          !isa<ConstantPointerNull>(c.getArgOperand(1)) ||
          !isa<ConstantPointerNull>(c.getArgOperand(3)))
        return false;
      auto *worker = dyn_cast<Function>(c.getArgOperand(2));
      return worker && !worker->isDeclaration() && worker->arg_size() == 1 &&
             worker->getArg(0)->getType()->isPointerTy() && worker->getReturnType()->isPointerTy() &&
             record(nullptr, &c, state, c.getArgOperand(0), dl.getIntPtrType(c.getContext()), true, false) &&
             scan(*worker, &c, nullptr, {});
    }
    if (name == "pthread_join") {
      if (outer || spawn || c.arg_size() != 2 || !isa<ConstantPointerNull>(c.getArgOperand(1)))
        return false;
      noteJoin(c);
      return true;
    }
    if (name == "pthread_mutex_lock" || name == "pthread_mutex_unlock") {
      if (c.arg_size() != 1)
        return false;
      auto *g = dyn_cast<GlobalVariable>(c.getArgOperand(0));
      if (!g || !ir::defaultMutex(*g))
        return false;
      mutexes.insert(g);
      if (name == "pthread_mutex_lock")
        return state.locks.insert(g).second;
      return state.locks.erase(g) != 0;
    }
    if ((name == "__VERIFIER_atomic_begin" || name == "__VERIFIER_atomic_end") &&
        (!c.arg_empty() || !c.getType()->isVoidTy()))
      return false;
    if (name == "__VERIFIER_atomic_begin") {
      ++state.depth;
      return true;
    }
    if (name == "__VERIFIER_atomic_end") {
      if (!state.depth)
        return false;
      --state.depth;
      return true;
    }
    if (name == "pthread_exit")
      return !state.depth;
    return (name.starts_with("__VERIFIER_nondet_") && c.arg_empty()) ||
           is_contained<StringRef>({"__VERIFIER_assert", "__VERIFIER_assume",
                                    "abort", "__assert_fail"}, name);
  }

  // Carry exact protection across CFG edges, requiring agreement at joins
  // and back edges. Direct helpers inherit and must restore their caller's
  // state. A helper's accesses occupy its call site in the main thread.
  bool scan(Function &f, CallInst *spawn, Instruction *outer, const Protection &initial) {
    if (any_of(f.args(), [](Argument &a) { return a.hasByValAttr(); }) ||
        !active.insert(&f).second)
      return false;
    std::map<BasicBlock *, Protection> incoming{{&f.getEntryBlock(), initial}};
    SmallVector<BasicBlock *> pending{&f.getEntryBlock()};
    while (!pending.empty()) {
      auto *bb = pending.pop_back_val();
      Protection state = incoming.at(bb);
      for (Instruction &i : *bb) {
        auto access = [&](Value *ptr, Type *type, bool write) {
          return record(spawn, outer ? outer : &i, state, ptr, type, write, i.isAtomic());
        };
        if (auto *l = dyn_cast<LoadInst>(&i)) {
          if (!access(l->getPointerOperand(), l->getType(), false))
            return false;
        } else if (auto *s = dyn_cast<StoreInst>(&i)) {
          Type *type = s->getValueOperand()->getType();
          if (!access(s->getPointerOperand(), type, true))
            return false;
        } else if (auto *a = dyn_cast<AtomicRMWInst>(&i)) {
          if (!access(a->getPointerOperand(), a->getType(), true))
            return false;
        } else if (auto *a = dyn_cast<AtomicCmpXchgInst>(&i)) {
          if (!access(a->getPointerOperand(), a->getCompareOperand()->getType(), true))
            return false;
        } else if (auto *c = dyn_cast<CallInst>(&i)) {
          if (!call(*c, spawn, outer, state))
            return false;
        } else if (isa<CallBase, PtrToIntInst>(i) || i.mayReadOrWriteMemory()) {
          return false;
        }
      }
      if (isa<ReturnInst>(bb->getTerminator()) && !(state == initial))
        return false;
      for (BasicBlock *next : successors(bb)) {
        auto [it, inserted] = incoming.emplace(next, state);
        if (inserted)
          pending.push_back(next);
        else if (!(it->second == state))
          return false;
      }
    }
    active.erase(&f);
    return true;
  }

  bool precedes(const Access &a, const Access &b) {
    Instruction *start = b.spawn ? b.spawn : b.site;
    if (!a.spawn)
      return b.spawn && !isPotentiallyReachable(b.spawn, a.site);
    auto it = joined.find(a.spawn);
    return it != joined.end() && dom.dominates(it->second, start);
  }

  bool safe(const Access &a, const Access &b) {
    if ((!a.write && !b.write) || a.end <= b.begin || b.end <= a.begin ||
        (a.atomic && b.atomic))
      return true;
    if (a.spawn == b.spawn && (!a.spawn || !repeated.contains(a.spawn->getParent())))
      return true;
    for (auto *lock : a.protection.locks)
      if (b.protection.locks.count(lock))
        return true;
    return precedes(a, b) || precedes(b, a);
  }

public:
  explicit Proof(Function &f) : entry(f), dl(f.getParent()->getDataLayout()), dom(f) {}

  bool run() {
    for (auto it = scc_begin(&entry); !it.isAtEnd(); ++it)
      if (it.hasCycle())
        repeated.insert(it->begin(), it->end());
    if (!scan(entry, nullptr, nullptr, {}))
      return false;
    for (const auto &[g, list] : accesses) {
      if (mutexes.count(g))
        return false;
      for (size_t i = 0; i < list.size(); ++i)
        for (size_t j = i; j < list.size(); ++j)
          if (!safe(list[i], list[j]))
            return false;
    }
    return true;
  }
};
} // namespace

bool provesRaceFreedom(Function &entry) { return Proof(entry).run(); }
} // namespace vereda::analysis
