// Stage analysis: prove race freedom from points-to targets, thread lifetimes,
// pre-spawn publication, and lockset protection at each access.
#include "analysis/race.h"
#include "analysis/andersen.h"
#include "ir/callee.h"
#include "ir/mutex.h"

#include <llvm/ADT/SCCIterator.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/IR/CFG.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>

#include <limits>
#include <map>
#include <optional>
#include <set>

using namespace llvm;

namespace vereda::analysis {
namespace {
constexpr uint64_t WholeObjectEnd = std::numeric_limits<uint64_t>::max();

using Lock = std::pair<const GlobalVariable *, uint64_t>;

struct Protection {
  std::set<Lock> locks;
  unsigned depth = 0;
  auto operator<=>(const Protection &) const = default;
};

struct Access {
  // Null denotes the initial thread. Each spawn in a cycle can stand for
  // multiple concurrent executions, including at the same instruction.
  CallInst *spawn;
  Instruction *site;
  uint64_t begin, end;
  bool write, atomic;
  Protection protection;
  auto operator<=>(const Access &) const = default;
};

class Proof {
  Function &entry;
  const DataLayout &dl;
  DominatorTree dom;
  PointsTo pt;
  SmallPtrSet<BasicBlock *, 16> repeated;
  SmallPtrSet<Function *, 8> active;
  std::map<const Value *, std::vector<Access>> accesses;
  using Context = std::tuple<Function *, CallInst *, Instruction *, Protection>;
  std::set<Context> completed;
  std::set<Lock> mutexes;
  std::map<Lock, uint64_t> lockWidths;
  std::map<Lock, uint64_t> lockAlignments;
  std::vector<CallInst *> spawns;
  std::vector<std::pair<Lock, Instruction *>> mutexInits;
  std::map<CallInst *, CallInst *> joined;

  // Record an access to every object ptr may point to. When ptr has a single
  // known base object at a constant in-bounds offset, keep the exact byte
  // range; otherwise cover the whole object conservatively.
  bool record(CallInst *spawn, Instruction *site, const Protection &state,
              Value *ptr, std::optional<uint64_t> width, bool write, bool atomic) {
    // Worker ordering depends on the spawn, while the main thread
    // needs the original site for dominance and reachability.
    if (spawn)
      site = nullptr;
    if (!ptr->getType()->isPointerTy())
      return false;
    auto res = pt.targets(ptr);
    if (!res.complete)
      return false;
    int64_t constOff = 0;
    const Value *constBase =
        width ? GetPointerBaseWithConstantOffset(ptr, constOff, dl) : nullptr;
    if (auto exact = pt.singleton(ptr); exact && exact->second <= uint64_t(INT64_MAX)) {
      constBase = exact->first;
      constOff = int64_t(exact->second);
    }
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
    // Only direct loads and stores and the create's handle argument may use
    // the slot. Any other use of its address could name another thread.
    CallInst *create = nullptr;
    for (Use &use : slot->uses()) {
      auto *user = use.getUser();
      if (isa<LoadInst, LifetimeIntrinsic>(user) ||
          (isa<StoreInst>(user) && use.getOperandNo() == StoreInst::getPointerOperandIndex()))
        continue;
      auto *c = dyn_cast<CallInst>(user);
      auto *fn = c ? ir::calledFunction(*c) : nullptr;
      if (create || !fn || fn->getName() != "pthread_create" || !c->isArgOperand(&use) ||
          c->getArgOperandNo(&use) != 0 || repeated.contains(c->getParent()) ||
          !dom.dominates(c, load))
        return;
      create = c;
    }
    if (!create)
      return;
    for (User *u : slot->users())
      if (isa<StoreInst, LifetimeIntrinsic>(u) &&
          afterSpawn(create, cast<Instruction>(u)) &&
          isPotentiallyReachable(cast<Instruction>(u), load))
        return;
    joined[create] = &join;
  }

  // Only a unique, exact points-to fact identifies a lock. In particular,
  // a symbolic index into one global array is not a singleton lock.
  std::optional<Lock> resolveMutex(Value *ptr) {
    auto target = pt.singleton(ptr);
    if (!target)
      return std::nullopt;
    auto *g = dyn_cast<GlobalVariable>(target->first);
    if (!g || !g->hasInitializer() || !g->getInitializer()->isNullValue() ||
        g->isConstant() || g->isThreadLocal() || g->isExternallyInitialized())
      return std::nullopt;
    auto found = [&](Type *type) -> std::optional<Lock> {
      Lock lock{g, target->second};
      lockWidths[lock] = dl.getTypeAllocSize(type).getFixedValue();
      lockAlignments[lock] = dl.getABITypeAlign(type).value();
      return lock;
    };
    if (!target->second && ir::defaultMutex(*g))
      return found(g->getValueType());
    Type *ty = g->getValueType();
    uint64_t off = target->second;
    while (true) {
      if (auto *st = dyn_cast<StructType>(ty)) {
        if (st->hasName() && (st->getName() == "union.pthread_mutex_t" ||
                              st->getName() == "struct.pthread_mutex_t"))
          return off == 0 ? found(st) : std::nullopt;
        if (st->isOpaque() || st->isPacked())
          return std::nullopt;
        auto *layout = dl.getStructLayout(st);
        if (off >= layout->getSizeInBytes())
          return std::nullopt;
        unsigned i = layout->getElementContainingOffset(off);
        off -= layout->getElementOffset(i);
        ty = st->getElementType(i);
      } else if (auto *arr = dyn_cast<ArrayType>(ty)) {
        uint64_t size = dl.getTypeAllocSize(arr->getElementType()).getFixedValue();
        if (!size || off / size >= arr->getNumElements())
          return std::nullopt;
        off %= size;
        ty = arr->getElementType();
      } else {
        return std::nullopt;
      }
    }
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
        !(library && (name == "pthread_mutex_init" || ir::outputWithoutCountStore(c, name) ||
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
    if (name == "__vereda_uninitialised") {
      return c.arg_size() == 1 && c.getType()->isVoidTy() &&
             record(spawn, outer ? outer : &c, state, c.getArgOperand(0),
                    std::nullopt, true, false);
    }
    if (name == "pthread_mutex_init" || name == "__vereda_mutex_init") {
      if (spawn || !c.getType()->isIntegerTy(32) ||
          c.arg_size() != (name == "pthread_mutex_init" ? 2u : 4u) ||
          !isa<ConstantPointerNull>(c.getArgOperand(1)))
        return false;
      auto g = resolveMutex(c.getArgOperand(0));
      // Initialising a held mutex releases it in effect: refuse rather
      // than keep the accesses after it protected.
      if (!g || state.locks.count(*g))
        return false;
      mutexes.insert(*g);
      if (name == "__vereda_mutex_init") {
        auto *size = dyn_cast<ConstantInt>(c.getArgOperand(2));
        auto *align = dyn_cast<ConstantInt>(c.getArgOperand(3));
        if (!size || !align || size->getValue() != lockWidths.at(*g) ||
            align->getValue() != lockAlignments.at(*g))
          return false;
      }
      mutexInits.emplace_back(*g, outer ? outer : &c);
      return true;
    }
    if (name == "pthread_mutex_lock" || name == "pthread_mutex_unlock") {
      if (c.arg_size() != 1)
        return false;
      auto g = resolveMutex(c.getArgOperand(0));
      if (!g)
        return false;
      mutexes.insert(*g);
      if (name == "pthread_mutex_lock")
        return state.locks.insert(*g).second;
      return state.locks.erase(*g) != 0;
    }
    if (name == "pthread_mutex_trylock") {
      if (c.arg_size() != 1 || !c.hasOneUse())
        return false;
      auto *cmp = dyn_cast<ICmpInst>(*c.user_begin());
      auto *br = dyn_cast<CondBrInst>(c.getParent()->getTerminator());
      auto g = resolveMutex(c.getArgOperand(0));
      if (!g || !cmp || !br || br->getCondition() != cmp ||
          br->getSuccessor(0) == br->getSuccessor(1) ||
          !cmp->hasOneUse() || !cmp->isEquality() ||
          cmp->getOperand(0) != &c ||
          !(isa<ConstantInt>(cmp->getOperand(1)) &&
            cast<ConstantInt>(cmp->getOperand(1))->isZero()))
        return false;
      // Nothing between trylock and its branch may observe a missing lock.
      for (auto *i = c.getNextNode(); i != br; i = i->getNextNode())
        if (i != cmp && !isa<DbgInfoIntrinsic>(i))
          return false;
      mutexes.insert(*g);
      return !state.locks.count(*g);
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
    if (ir::outputWithoutCountStore(c, name)) {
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
    if (active.contains(&f))
      return false;
    Context context{&f, spawn, spawn ? nullptr : outer, initial};
    if (completed.contains(context))
      return true;
    if (any_of(f.args(), [](Argument &a) { return a.hasByValAttr(); }))
      return false;
    active.insert(&f);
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
        Protection edge = state;
        if (auto *br = dyn_cast<CondBrInst>(bb->getTerminator()); br) {
          if (auto *cmp = dyn_cast<ICmpInst>(br->getCondition())) {
            if (auto *c = dyn_cast<CallInst>(cmp->getOperand(0));
                c && ir::calledFunction(*c) &&
                ir::calledFunction(*c)->getName() == "pthread_mutex_trylock") {
              unsigned success = cmp->getPredicate() == ICmpInst::ICMP_EQ ? 0 : 1;
              auto g = resolveMutex(c->getArgOperand(0));
              if (next == br->getSuccessor(success) && g)
                edge.locks.insert(*g);
            }
          }
        }
        auto [it, inserted] = incoming.emplace(next, edge);
        if (inserted)
          pending.push_back(next);
        else if (!(it->second == edge))
          return false;
      }
    }
    active.erase(&f);
    completed.insert(std::move(context));
    return true;
  }

  // Spawns in one block share a successor closure. On a cycle even
  // earlier instructions in that block are reachable on the next visit.
  DenseMap<BasicBlock *, SmallPtrSet<BasicBlock *, 8>> reachable;
  bool afterSpawn(CallInst *spawn, Instruction *site) {
    auto *start = spawn->getParent();
    if (start == site->getParent())
      return repeated.contains(start) || site == spawn || spawn->comesBefore(site);
    auto [it, fresh] = reachable.try_emplace(start);
    auto &seen = it->second;
    if (fresh) {
      SmallVector<BasicBlock *> work{start};
      while (!work.empty()) {
        auto *block = work.pop_back_val();
        for (BasicBlock *succ : successors(block))
          if (seen.insert(succ).second)
            work.push_back(succ);
      }
    }
    return seen.contains(site->getParent());
  }

  bool precedes(const Access &a, const Access &b) {
    Instruction *start = b.spawn ? b.spawn : b.site;
    if (!a.spawn)
      return b.spawn && !afterSpawn(b.spawn, a.site);
    auto it = joined.find(a.spawn);
    return it != joined.end() && dom.dominates(it->second, start);
  }

  bool safe(const Value *obj, const Access &a, const Access &b, bool threadPrivateLocal) {
    if (a.end <= b.begin || b.end <= a.begin ||
        (a.atomic && b.atomic))
      return true;
    if (a.spawn == b.spawn &&
        (!a.spawn || !repeated.contains(a.spawn->getParent()) || threadPrivateLocal))
      return true;
    for (auto lock : a.protection.locks)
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
        if (afterSpawn(sp, init))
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
    for (auto &[obj, list] : accesses) {
      // A repeated spawn is still checked against itself below.
      llvm::sort(list);
      list.erase(std::unique(list.begin(), list.end()), list.end());
      // Ordinary accesses must not touch synchronization bytes. Distinct
      // data fields in a structure containing a mutex remain ordinary data.
      for (Lock m : mutexes)
        if (m.first == obj)
          for (const Access &a : list)
            if (a.begin < m.second + lockWidths.at(m) && m.second < a.end)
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
      // Include a write paired with itself for repeated dynamic spawns.
      auto reads = llvm::partition(list, [](const Access &a) { return a.write; });
      for (auto i = list.begin(); i != reads; ++i)
        for (auto j = i; j != list.end(); ++j)
          if (!safe(obj, *i, *j, threadPrivateLocal))
            return false;
    }
    return true;
  }
};
} // namespace

bool provesRaceFreedom(Function &entry) { return Proof(entry).run(); }
} // namespace vereda::analysis
