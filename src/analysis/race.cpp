// Stage analysis: prove race freedom from points-to targets, thread lifetimes,
// pre-spawn publication, and lockset protection at each access.
#include "analysis/race.h"
#include "analysis/andersen.h"
#include "ir/callee.h"
#include "ir/mutex.h"

#include <llvm/ADT/SCCIterator.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>

#include <cctype>
#include <limits>
#include <map>
#include <optional>
#include <set>

using namespace llvm;

namespace vereda::analysis {
namespace {
constexpr uint64_t WholeObjectEnd = std::numeric_limits<uint64_t>::max();

struct Protection {
  std::set<const GlobalVariable *> locks;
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

bool isSafePrintf(const CallInst &c, StringRef name) {
  if (name == "puts" || name == "putchar")
    return true;
  if (name != "printf" || c.arg_empty())
    return false;
  StringRef fmt;
  if (!getConstantStringInfo(c.getArgOperand(0), fmt))
    return false;
  for (size_t i = 0; i < fmt.size(); ++i) {
    if (fmt[i] != '%')
      continue;
    ++i;
    while (i < fmt.size() && !std::isalpha(static_cast<unsigned char>(fmt[i])) && fmt[i] != '%')
      ++i;
    while (i < fmt.size() &&
           is_contained<char>({'h', 'l', 'j', 'z', 't', 'L'}, fmt[i]))
      ++i;
    if (i < fmt.size() && fmt[i] == 'n')
      return false;
  }
  return true;
}

class Proof {
  Function &entry;
  const DataLayout &dl;
  DominatorTree dom;
  PointsTo pt;
  SmallPtrSet<BasicBlock *, 16> repeated;
  SmallPtrSet<Function *, 8> active;
  std::map<const Value *, std::vector<Access>> accesses;
  std::set<const GlobalVariable *> mutexes;
  std::vector<CallInst *> spawns;
  std::vector<std::pair<const GlobalVariable *, CallInst *>> mutexInits;
  std::map<CallInst *, CallInst *> joined;

  // Record an access to every object ptr may point to. When ptr has a single
  // known base object at a constant in-bounds offset, keep the exact byte
  // range; otherwise cover the whole object conservatively.
  bool record(CallInst *spawn, Instruction *site, const Protection &state,
              Value *ptr, std::optional<uint64_t> width, bool write, bool atomic) {
    if (!ptr->getType()->isPointerTy())
      return false;
    auto res = pt.targets(ptr);
    if (!res.complete)
      return false;
    int64_t constOff = 0;
    const Value *constBase =
        width ? GetPointerBaseWithConstantOffset(ptr, constOff, dl) : nullptr;
    for (const Value *obj : res.objects) {
      if (auto *g = dyn_cast<GlobalVariable>(obj)) {
        if (!g->hasInitializer() || g->isThreadLocal() || g->isExternallyInitialized())
          return false;
        uint64_t begin = 0, end = WholeObjectEnd;
        if (width && constBase == g) {
          TypeSize size = dl.getTypeAllocSize(g->getValueType());
          if (constOff < 0 || size.isScalable() || uint64_t(constOff) > size.getFixedValue() ||
              *width > size.getFixedValue() - uint64_t(constOff))
            return false;
          begin = uint64_t(constOff);
          end = begin + *width;
        }
        accesses[g].push_back({spawn, site, begin, end, write, atomic || state.depth != 0, state});
      } else if (auto *local = dyn_cast<AllocaInst>(obj)) {
        if (!local->isStaticAlloca())
          return false;
        uint64_t begin = 0, end = WholeObjectEnd;
        if (width && constBase == local) {
          auto size = local->getAllocationSize(dl);
          if (constOff < 0 || !size || size->isScalable() ||
              uint64_t(constOff) > size->getFixedValue() ||
              *width > size->getFixedValue() - uint64_t(constOff))
            return false;
          begin = uint64_t(constOff);
          end = begin + *width;
        }
        accesses[local].push_back(
            {spawn, site, begin, end, write, atomic || state.depth != 0, state});
      } else if (isa<CallBase>(obj)) {
        // Heap allocation site: represent conservatively as a whole object.
        accesses[obj].push_back(
            {spawn, site, 0, WholeObjectEnd, write, atomic || state.depth != 0, state});
      } else {
        return false;
      }
    }
    return true;
  }

  bool recordTyped(CallInst *spawn, Instruction *site, const Protection &state,
                   Value *ptr, Type *type, bool write, bool atomic) {
    TypeSize width = dl.getTypeStoreSize(type);
    if (width.isScalable())
      return false;
    return record(spawn, site, state, ptr, width.getFixedValue(), write, atomic);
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

  const GlobalVariable *resolveMutex(Value *ptr) const {
    auto res = pt.targets(ptr);
    if (!res.complete || res.objects.size() != 1)
      return nullptr;
    auto *g = dyn_cast<GlobalVariable>(res.objects[0]);
    if (!g || !ir::defaultMutex(*g))
      return nullptr;
    return g;
  }

  bool call(CallInst &c, CallInst *spawn, Instruction *outer, Protection &state) {
    Function *fn = ir::calledFunction(c);
    if (!fn)
      return false;
    // A by-value aggregate entails an implicit read at the call site.
    for (unsigned i = 0; i < c.arg_size(); ++i)
      if (c.isByValArgument(i))
        return false;
    if (isa<LifetimeIntrinsic, DbgInfoIntrinsic, AssumeInst>(c)) {
      if (isa<LifetimeIntrinsic>(c))
        return isa<AllocaInst>(getUnderlyingObject(c.getArgOperand(0)));
      return true;
    }
    if (auto *mc = dyn_cast<MemTransferInst>(&c)) {
      return record(spawn, outer ? outer : &c, state, mc->getRawSource(), std::nullopt, false,
                    false) &&
             record(spawn, outer ? outer : &c, state, mc->getRawDest(), std::nullopt, true, false);
    }
    if (auto *ms = dyn_cast<MemSetInst>(&c)) {
      return record(spawn, outer ? outer : &c, state, ms->getRawDest(), std::nullopt, true, false);
    }
    StringRef name = fn->getName();
    bool library = ir::hasLibrarySemantics(*fn);
    if (!fn->isDeclaration() &&
        !(library && (name == "pthread_mutex_init" || isSafePrintf(c, name) ||
                      name == "malloc" || name == "calloc" || name == "aligned_alloc" ||
                      name == "valloc" || name == "free" || name == "sleep" ||
                      name == "usleep" || name == "sched_yield")))
      return !name.starts_with("pthread_") && scan(*fn, spawn, outer ? outer : &c, state);
    if (name.starts_with("pthread_") && name != "pthread_exit" && !c.getType()->isIntegerTy(32))
      return false;
    if (name == "pthread_create") {
      if (outer || spawn || c.arg_size() != 4 ||
          !isa<ConstantPointerNull>(c.getArgOperand(1)))
        return false;
      auto *worker = dyn_cast<Function>(c.getArgOperand(2)->stripPointerCasts());
      if (!worker || worker->isDeclaration() || worker->arg_size() != 1 ||
          !worker->getArg(0)->getType()->isPointerTy() || !worker->getReturnType()->isPointerTy())
        return false;
      spawns.push_back(&c);
      return recordTyped(nullptr, &c, state, c.getArgOperand(0),
                         dl.getIntPtrType(c.getContext()), true, false) &&
             scan(*worker, &c, nullptr, {});
    }
    if (name == "pthread_join") {
      if (outer || spawn || c.arg_size() != 2 || !isa<ConstantPointerNull>(c.getArgOperand(1)))
        return false;
      noteJoin(c);
      return true;
    }
    if (name == "pthread_mutex_init") {
      if (outer || spawn || c.arg_size() != 2 || !isa<ConstantPointerNull>(c.getArgOperand(1)))
        return false;
      const GlobalVariable *g = resolveMutex(c.getArgOperand(0));
      if (!g)
        return false;
      mutexes.insert(g);
      mutexInits.emplace_back(g, &c);
      return true;
    }
    if (name == "pthread_mutex_lock" || name == "pthread_mutex_unlock") {
      if (c.arg_size() != 1)
        return false;
      const GlobalVariable *g = resolveMutex(c.getArgOperand(0));
      if (!g)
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
    if (name == "malloc" || name == "calloc" || name == "aligned_alloc" || name == "valloc")
      return c.getType()->isPointerTy();
    if (name == "free" && c.arg_size() == 1)
      return record(spawn, outer ? outer : &c, state, c.getArgOperand(0), std::nullopt, true,
                    false);
    if (isSafePrintf(c, name)) {
      for (unsigned i = (name == "printf" ? 1u : 0u); i < c.arg_size(); ++i)
        if (c.getArgOperand(i)->getType()->isPointerTy())
          if (!record(spawn, outer ? outer : &c, state, c.getArgOperand(i), std::nullopt, false,
                      false))
            return false;
      return true;
    }
    return (name.starts_with("__VERIFIER_nondet_") && c.arg_empty() &&
            !c.getType()->isPointerTy()) ||
           is_contained<StringRef>({"__VERIFIER_assert", "__VERIFIER_assume", "abort",
                                    "__assert_fail", "exit", "_exit", "sleep", "usleep",
                                    "sched_yield"},
                                   name);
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
          return recordTyped(spawn, outer ? outer : &i, state, ptr, type, write, i.isAtomic());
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
        } else if (isa<CallBase, PtrToIntInst, IntToPtrInst>(i) || i.mayReadOrWriteMemory()) {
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

  bool safe(const Value *obj, const Access &a, const Access &b, bool threadPrivateLocal) {
    if ((!a.write && !b.write) || a.end <= b.begin || b.end <= a.begin ||
        (a.atomic && b.atomic))
      return true;
    if (a.spawn == b.spawn &&
        (!a.spawn || !repeated.contains(a.spawn->getParent()) || threadPrivateLocal))
      return true;
    for (auto *lock : a.protection.locks)
      if (b.protection.locks.count(lock))
        return true;
    return precedes(a, b) || precedes(b, a);
  }

public:
  explicit Proof(Function &f) : entry(f), dl(f.getParent()->getDataLayout()), dom(f), pt(f) {}

  bool run() {
    if (!pt.valid())
      return false;
    for (auto it = scc_begin(&entry); !it.isAtEnd(); ++it)
      if (it.hasCycle())
        repeated.insert(it->begin(), it->end());
    if (!scan(entry, nullptr, nullptr, {}))
      return false;
    // Every pthread_mutex_init must strictly precede all thread spawns.
    for (auto [m, init] : mutexInits)
      for (CallInst *sp : spawns)
        if (isPotentiallyReachable(sp, init))
          return false;
    // Collect any alloca whose address was stored into another object; such a
    // local could be observed by another dynamic thread invocation.
    SmallPtrSet<const Value *, 8> storedLocals;
    bool unknownStored = false;
    for (const auto &[obj, list] : accesses) {
      auto stored = pt.stored(obj);
      // Unknown byte contents may hide a local address. Disable the private
      // local shortcut, but retain proofs from disjoint objects and ordering.
      unknownStored |= !stored.complete;
      for (const Value *target : stored.objects)
        if (isa<AllocaInst>(target))
          storedLocals.insert(target);
    }
    for (const auto &[obj, list] : accesses) {
      if (auto *g = dyn_cast<GlobalVariable>(obj); g && mutexes.count(g))
        return false;
      bool threadPrivateLocal = false;
      if (auto *local = dyn_cast<AllocaInst>(obj);
          local && !unknownStored && !pt.escaped(local) && !storedLocals.contains(local) &&
          !list.empty()) {
        CallInst *owner = list[0].spawn;
        threadPrivateLocal =
            owner != nullptr &&
            all_of(list, [&](const Access &a) { return a.spawn == owner; });
      }
      for (size_t i = 0; i < list.size(); ++i)
        for (size_t j = i; j < list.size(); ++j)
          if (!safe(obj, list[i], list[j], threadPrivateLocal))
            return false;
    }
    return true;
  }
};
} // namespace

bool provesRaceFreedom(Function &entry) { return Proof(entry).run(); }
} // namespace vereda::analysis
