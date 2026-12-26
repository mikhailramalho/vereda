// Stage analysis: prove race freedom from points-to targets, thread lifetimes,
// pre-spawn publication, and lockset protection at each access.
#include "analysis/loop_cache.h"
#include "analysis/race.h"
#include "analysis/andersen.h"
#include "analysis/thread_graph.h"
#include "analysis/index_range.h"
#include "ir/address_integers.h"
#include "ir/callee.h"
#include "ir/mutex.h"

#include <llvm/ADT/SCCIterator.h>
#include <llvm/ADT/SmallBitVector.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <llvm/Support/MathExtras.h>

#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>

using namespace llvm;

namespace vereda::analysis {
namespace {
constexpr uint64_t WholeObjectEnd = std::numeric_limits<uint64_t>::max();

using Lock = std::pair<const GlobalVariable *, uint64_t>;

struct Protection {
  SmallBitVector locks;
  unsigned depth = 0;
  bool holds(unsigned id) const { return id < locks.size() && locks.test(id); }
  bool acquire(unsigned id) {
    if (holds(id))
      return false;
    if (id >= locks.size())
      locks.resize(id + 1);
    locks.set(id);
    return true;
  }
  void trim() { locks.resize(locks.find_last() + 1); }
  bool release(unsigned id) {
    if (!holds(id))
      return false;
    locks.reset(id);
    trim();
    return true;
  }

  bool operator==(const Protection &) const = default;
  auto operator<=>(const Protection &b) const {
    if (auto order = depth <=> b.depth; order != 0)
      return order;
    if (auto order = locks.size() <=> b.locks.size(); order != 0)
      return order;
    for (int i = locks.find_first(), j = b.locks.find_first(); i != -1 || j != -1;
         i = locks.find_next(i), j = b.locks.find_next(j))
      if (i != j)
        return i <=> j;
    return std::strong_ordering::equal;
  }
};

// A created thread. Its creation occupies site in the root function of its
// parent (null for the initial thread). One record stands for many concurrent
// executions when the creation may run more than once.
struct Thread {
  const Thread *parent;
  CallInst *create;
  Instruction *site;
  bool many;
};

struct Access {
  // Null denotes the initial thread.
  const Thread *spawn;
  Instruction *site;
  // Bytes begin to end; with a stride, those bytes in any of its multiples.
  uint64_t begin, end, stride;
  bool write, atomic;
  Protection protection;
  auto operator<=>(const Access &) const = default;
};

bool disjoint(uint64_t begin, uint64_t end, uint64_t stride, const Access &a) {
  stride = std::gcd(stride, a.stride);
  if (!stride || end == WholeObjectEnd || a.end == WholeObjectEnd)
    return !stride && (end <= a.begin || a.end <= begin);
  uint64_t gap = ((a.begin % stride) + stride - begin % stride) % stride;
  uint64_t width = end - begin, other = a.end - a.begin;
  return gap && gap >= width && stride - gap >= other;
}

// Follow an SSA pointer through joins, direct calls and returns. A TLS
// address may be used for memory access in this thread. A number carried
// in a pointer may cross a spawn but must never become an address.
enum class PointerFlow { Local, Number };

const Function *workerAt(const CallInst &c) {
  const Function *f = ir::calledFunction(c);
  if (!f || !f->isDeclaration() || ir::syncOp(f->getName()) != ir::SyncOp::Create || c.arg_size() != 4)
    return nullptr;
  return dyn_cast<Function>(c.getArgOperand(2));
}

bool confined(const Function &entry, const Value *root, PointerFlow flow,
              SmallPtrSetImpl<const Value *> &proved, bool ignoredResults = false) {
  SmallPtrSet<const Value *, 16> seen;
  SmallVector<const Value *, 16> work;
  auto push = [&](const Value *v) {
    // Null has no address to follow and may be shared by unrelated uses.
    if (!isa<ConstantPointerNull>(v) && !proved.contains(v) && seen.insert(v).second)
      work.push_back(v);
  };
  push(root);
  while (!work.empty()) {
    const Value *v = work.pop_back_val();
    if (!v->getType()->isPointerTy())
      return false;
    // Every source of a numeric handle must itself be a number. For
    // TLS we start at the object and check only its uses: record checks
    // every other possible target of a merged pointer independently.
    if (auto *arg = dyn_cast<Argument>(v)) {
      const Function *f = arg->getParent();
      if (arg->hasByValAttr() || f == &entry || f->use_empty())
        return false;
      for (const Use &u : f->uses()) {
        auto *c = dyn_cast<CallInst>(u.getUser());
        if (!c)
          return false;
        if (c->isCallee(&u) && arg->getArgNo() < c->arg_size()) {
          if (flow == PointerFlow::Number)
            push(c->getArgOperand(arg->getArgNo()));
        } else if (flow == PointerFlow::Number && workerAt(*c) == f &&
                   &u == &c->getArgOperandUse(2) && f->arg_size() == 1) {
          push(c->getArgOperand(3));
        } else
          return false;
      }
    } else if (flow == PointerFlow::Number) {
      if (auto *phi = dyn_cast<PHINode>(v)) {
        for (Value *in : phi->incoming_values())
          push(in);
      } else if (auto *sel = dyn_cast<SelectInst>(v)) {
        push(sel->getTrueValue());
        push(sel->getFalseValue());
      } else if (auto *c = dyn_cast<CallInst>(v)) {
        const Function *f = ir::calledFunction(*c);
        if (!f || ir::hasLibrarySemantics(*f) || !f->getReturnType()->isPointerTy())
          return false;
        for (const BasicBlock &bb : *f)
          if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
            push(ret->getReturnValue());
      } else if (Operator::getOpcode(v) != Instruction::IntToPtr)
        return false;
    }
    for (const Use &u : v->uses()) {
      const User *user = u.getUser();
      if (isa<PHINode, SelectInst>(user) || (flow == PointerFlow::Local && isa<GEPOperator>(user))) {
        push(user);
      } else if (auto *c = dyn_cast<CallInst>(user)) {
        if (!c->isArgOperand(&u))
          return false;
        unsigned i = c->getArgOperandNo(&u);
        if (c->isByValArgument(i))
          return false;
        const Function *f = ir::calledFunction(*c);
        if (flow == PointerFlow::Number && i == 3 && f && f->isDeclaration()) {
          f = workerAt(*c);
          i = 0;
        }
        if (!f || ir::hasLibrarySemantics(*f) || i >= f->arg_size())
          return false;
        push(f->getArg(i));
      } else if (auto *ret = dyn_cast<ReturnInst>(user)) {
        const Function *f = ret->getFunction();
        if (f == &entry || f->use_empty())
          return false;
        for (const Use &caller : f->uses()) {
          auto *c = dyn_cast<CallInst>(caller.getUser());
          // pointerStart represents a C11 int as a pointer. In this proof
          // every accepted join discards the result. The walker also uses
          // this traversal and must continue to check observable results.
          if (ignoredResults && flow == PointerFlow::Number && c && workerAt(*c) == f &&
              &caller == &c->getArgOperandUse(2))
            continue;
          if (!c || !c->isCallee(&caller))
            return false;
          push(c);
        }
      } else if (flow == PointerFlow::Number) {
        if (!ir::addressOperand(user))
          return false;
      } else if (!isa<LoadInst>(user) &&
                 !(isa<StoreInst>(user) && u.getOperandNo() == StoreInst::getPointerOperandIndex()) &&
                 !(isa<AtomicRMWInst, AtomicCmpXchgInst>(user) && u.getOperandNo() == 0))
        return false;
    }
  }
  proved.insert(seen.begin(), seen.end());
  return true;
}

class Proof {
  ThreadGraph graph;
  Function &entry;
  const DataLayout &dl;
  ModuleAnalyses &analyses;
  const PointsTo &pt;
  SmallPtrSet<BasicBlock *, 16> repeated;
  SmallPtrSet<Function *, 8> cyclesKnown;
  SmallPtrSet<Function *, 8> active;
  std::map<const Value *, std::vector<Access>> accesses;
  using Context = std::tuple<Function *, const Thread *, Instruction *, Protection>;
  struct Flow {
    std::map<BasicBlock *, Protection> incoming;
    Protection end;
    bool recorded = false;
  };
  std::map<Context, Flow> completed;
  bool recording = false;

  // Give every exact (object, byte offset) a stable bit for this proof.
  std::map<Lock, unsigned> lockIds;
  std::vector<Lock> byId;
  unsigned lockId(Lock lock) {
    auto [it, fresh] = lockIds.try_emplace(lock, byId.size());
    if (fresh)
      byId.push_back(lock);
    return it->second;
  }
  // Mutexes that some thread may unlock without owning exclude nobody.
  std::set<Lock> distrusted;
  std::set<Lock> mutexes;
  std::set<Lock> c11Locks;
  std::map<Lock, uint64_t> lockWidths;
  std::map<Lock, uint64_t> lockAlignments;
  using ThreadKey = std::tuple<const Thread *, CallInst *, Instruction *>;
  std::map<ThreadKey, std::unique_ptr<Thread>> threads;
  // Workers' own creations need the position of each worker access.
  bool nested = false;
  // The threads that run each allocation site, on the stack or the heap.
  std::map<const Value *, std::set<const Thread *>> allocators;
  std::vector<std::pair<Lock, Instruction *>> mutexInits;
  std::map<ThreadKey, CallInst *> joined;

  IndexRanges ranges;

  DominatorTree &dom(Function &f) {
    return analyses.get(f).dt;
  }

  bool cyclic(BasicBlock *bb) {
    if (cyclesKnown.insert(bb->getParent()).second)
      for (auto it = scc_begin(bb->getParent()); !it.isAtEnd(); ++it)
        if (it.hasCycle())
          repeated.insert(it->begin(), it->end());
    return repeated.contains(bb);
  }

  // Whether one activation of root runs i at most once: i and every call
  // leading to it lie outside cycles, and each function has one caller.
  bool once(Instruction *i, Function &root) {
    SmallPtrSet<Function *, 4> seen;
    while (!cyclic(i->getParent())) {
      Function *f = i->getFunction();
      if (!seen.insert(f).second)
        return false;
      if (f == &root)
        return none_of(f->users(), [&](User *u) {
          auto *c = dyn_cast<CallBase>(u);
          return !c || c->getCalledOperand() == f;
        });
      auto *call = f->hasOneUse() ? dyn_cast<CallInst>(*f->user_begin()) : nullptr;
      if (!call || call->getCalledOperand() != f)
        return false;
      i = call;
    }
    return false;
  }

  // Where a pointer may lie in one object: offset plus multiples of stride.
  struct Place {
    const Value *object;
    uint64_t stride, offset;
  };
  // The sum of the offsets between an object and a pointer: a multiple of
  // stride plus offset, modulo the address space, and at most reach away
  // from zero.
  struct Offsets {
    uint64_t stride = 0, offset = 0, reach = 0;
  };
  // Follow address arithmetic, arguments and merges back to the objects.
  // False if some source is unknown.
  bool places(Value *ptr, Offsets sum, std::vector<Place> &out,
              SmallPtrSetImpl<const Value *> &path) {
    if (out.size() > 32)
      return false;
    if (isa<ConstantPointerNull>(ptr))
      return true;
    if (isa<GlobalVariable, AllocaInst>(ptr)) {
      // Offsets that cannot leave half the address space never wrap: no
      // object is larger. A wrapped sum still keeps its remainder modulo a
      // power of two.
      auto *g = dyn_cast<GlobalVariable>(ptr);
      auto size =
          g ? dl.getTypeAllocSize(g->getValueType())
            : cast<AllocaInst>(ptr)->getAllocationSize(dl).value_or(TypeSize::getScalable(1));
      uint64_t half = uint64_t(1) << (dl.getIndexTypeSizeInBits(ptr->getType()) - 1);
      if (size.isScalable() || size.getFixedValue() >= half || sum.reach >= half) {
        if (!sum.stride)
          return false;
        sum.stride &= -sum.stride;
      }
      if (sum.stride)
        sum.offset = APInt(64, sum.offset).srem(APInt(64, sum.stride)).getSExtValue();
      if (int64_t(sum.offset) < 0 && !sum.stride)
        return false;
      if (int64_t(sum.offset) < 0)
        sum.offset += sum.stride;
      out.push_back({ptr, sum.stride, sum.offset});
      return true;
    }
    if (auto *gep = dyn_cast<GEPOperator>(ptr)) {
      unsigned bits = dl.getIndexTypeSizeInBits(ptr->getType());
      SmallMapVector<Value *, APInt, 4> scales;
      APInt constant(bits, 0);
      if (!gep->collectOffset(dl, bits, scales, constant))
        return false;
      sum.offset += uint64_t(constant.getSExtValue());
      sum.reach = SaturatingAdd(sum.reach, constant.abs().getZExtValue());
      auto *use = dyn_cast<Instruction>(gep);
      for (auto &[index, scale] : scales) {
        uint64_t width = scale.abs().getZExtValue();
        sum.stride = std::gcd(sum.stride, width);
        sum.reach = SaturatingMultiplyAdd(use ? ranges.magnitude(index, use) : UINT64_MAX, width,
                                          sum.reach);
      }
      return sum.stride <= uint64_t(INT32_MAX) && places(gep->getPointerOperand(), sum, out, path);
    }
    if (!path.insert(ptr).second)
      return false;
    bool ok = false;
    if (auto *phi = dyn_cast<PHINode>(ptr))
      ok = all_of(phi->incoming_values(), [&](Value *v) { return places(v, sum, out, path); });
    else if (auto *sel = dyn_cast<SelectInst>(ptr))
      ok = places(sel->getTrueValue(), sum, out, path) &&
           places(sel->getFalseValue(), sum, out, path);
    else if (auto *arg = dyn_cast<Argument>(ptr); arg && arg->getParent() != &entry)
      ok = all_of(arg->getParent()->users(), [&](User *u) {
        auto *c = dyn_cast<CallInst>(u);
        return c && c->getCalledOperand() == arg->getParent() && arg->getArgNo() < c->arg_size() &&
               places(c->getArgOperand(arg->getArgNo()), sum, out, path);
      });
    path.erase(ptr);
    return ok;
  }
  std::map<const Value *, std::optional<std::vector<Place>>> placed;
  const std::optional<std::vector<Place>> &places(Value *ptr) {
    auto [it, fresh] = placed.try_emplace(ptr);
    SmallPtrSet<const Value *, 8> path;
    std::vector<Place> out;
    if (fresh && places(ptr, {}, out, path))
      it->second = std::move(out);
    return it->second;
  }

  // Mutexes whose address is not one known place protect nothing here, but
  // an ordinary access must still keep off their bytes.
  struct Unknown {
    const Value *object;
    uint64_t begin, end, stride;
    auto operator<=>(const Unknown &) const = default;
  };
  std::vector<Instruction *> unknownInits;
  std::set<Unknown> unknownMutexes;
  std::set<const Value *> distrustedObjects;
  bool noteUnknownMutex(CallInst &c, bool releases, Protection &state) {
    Value *ptr = c.getArgOperand(0);
    auto targets = pt.targets(ptr);
    if (!targets.complete)
      return false;
    uint64_t size = 0;
    if (auto *md = c.getMetadata("vereda.pthread-init-size"))
      if (auto *k = mdconst::dyn_extract<ConstantInt>(md->getOperand(0)))
        size = k->getZExtValue();
    auto &known = places(ptr);
    for (const Value *obj : targets.objects) {
      if (!isa<GlobalVariable, AllocaInst, CallBase>(obj))
        return false;
      if (auto *g = dyn_cast<GlobalVariable>(obj); g && g->isThreadLocal())
        return false;
      bool found = false;
      if (known && size)
        for (const Place &p : *known)
          if (p.object == obj && (found = true))
            unknownMutexes.insert({obj, p.offset, p.offset + size, p.stride});
      if (!found)
        unknownMutexes.insert({obj, 0, WholeObjectEnd, 0});
      if (releases) {
        distrustedObjects.insert(obj);
        for (unsigned id : state.locks.set_bits())
          if (byId[id].first == obj)
            state.locks.reset(id);
        state.trim();
      }
    }
    return true;
  }

  SmallPtrSet<const Value *, 16> confinedAddresses, numericPointers;

  // Record an access to every object ptr may point to. When ptr has a single
  // known base object at a constant in-bounds offset, keep the exact byte
  // range; otherwise cover the whole object conservatively.
  bool record(const Thread *spawn, Instruction *site, const Protection &state, Value *ptr,
              std::optional<uint64_t> width, bool write, bool atomic) {
    if (!recording)
      return true;
    // Worker ordering depends on the spawn, while the main thread
    // needs the original site for dominance and reachability.
    if (spawn && !nested)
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
    auto &known = places(ptr);
    for (const Value *obj : res.objects) {
      if (auto *g = dyn_cast<GlobalVariable>(obj); g && g->isThreadLocal()) {
        if (!g->hasInitializer() || g->isExternallyInitialized() ||
            !confined(entry, g, PointerFlow::Local, confinedAddresses))
          return false;
        continue;
      }
      // A strided range serves only when nothing exact is known.
      if (width && constBase != obj && known && !isa<CallBase>(obj)) {
        std::vector<Place> here;
        copy_if(*known, std::back_inserter(here), [&](const Place &p) { return p.object == obj; });
        if (!here.empty() && all_of(here, [&](const Place &p) { return p.stride >= *width && p.offset <= WholeObjectEnd - *width; })) {
          if (auto *g = dyn_cast<GlobalVariable>(obj);
              g && (!g->hasInitializer() || g->isExternallyInitialized()))
            return false;
          if (auto *local = dyn_cast<AllocaInst>(obj); local && !local->isStaticAlloca())
            return false;
          for (const Place &p : here)
            accesses[obj].push_back({spawn, site, p.offset, p.offset + *width, p.stride, write,
                                     atomic || state.depth != 0, state});
          continue;
        }
      }
      if (auto *g = dyn_cast<GlobalVariable>(obj)) {
        if (!g->hasInitializer() || g->isExternallyInitialized())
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
        accesses[g].push_back(
            {spawn, site, begin, end, 0, write, atomic || state.depth != 0, state});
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
            {spawn, site, begin, end, 0, write, atomic || state.depth != 0, state});
      } else if (isa<CallBase>(obj)) {
        // Heap allocation site: represent conservatively as a whole object.
        accesses[obj].push_back(
            {spawn, site, 0, WholeObjectEnd, 0, write, atomic || state.depth != 0, state});
      } else {
        return false;
      }
    }
    return true;
  }

  bool recordTyped(const Thread *spawn, Instruction *site, const Protection &state, Value *ptr,
                   Type *type, bool write, bool atomic) {
    TypeSize width = dl.getTypeStoreSize(type);
    if (width.isScalable())
      return false;
    return record(spawn, site, state, ptr, width.getFixedValue(), write, atomic);
  }

  // A direct load from private storage after its only create. Initial
  // stores before creation are harmless. Any other writer loses provenance.
  void noteJoin(CallInst &join, const Thread *parent) {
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
      if (create || !fn || ir::syncOp(fn->getName()) != ir::SyncOp::Create || !c->isArgOperand(&use) ||
          c->getArgOperandNo(&use) != 0 || cyclic(c->getParent()) ||
          !dom(*c->getFunction()).dominates(c, load))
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
    joined[{parent, create, create}] = &join;
  }

  // Only a unique, exact points-to fact identifies a lock. In particular,
  // a symbolic index into one global array is not a singleton lock.
  static bool isMutexInit(const Instruction &i) {
    const Function *f = ir::calledFunction(cast<CallBase>(i));
    auto op = f ? ir::syncOp(f->getName()) : ir::SyncOp::None;
    return op == ir::SyncOp::MutexInit || op == ir::SyncOp::ModelMutexInit;
  }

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
        if (ir::namedSyncType(st, "pthread_mutex_t")) {
          if (off)
            return std::nullopt;
          auto lock = found(st);
          if (ir::c11SyncType(st))
            c11Locks.insert(*lock);
          return lock;
        }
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

  bool call(Function &f, const Thread *spawn, Instruction *outer, Protection &state) {
    auto end = scan(f, spawn, outer, state);
    if (end)
      state = *end;
    return end.has_value();
  }

  bool call(CallInst &c, const Thread *spawn, Instruction *outer, Protection &state) {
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
    // The linked byte routines have exactly the effects of the intrinsics.
    // Cover whole objects for symbolic lengths. Never substitute semantics
    // for a program-defined function with a library name.
    if (fn->getMetadata("vereda.linked.model") &&
        is_contained<StringRef>({"memcpy", "memmove", "memset"}, fn->getName())) {
      if (c.arg_size() != 3 || !c.getArgOperand(2)->getType()->isIntegerTy(dl.getPointerSizeInBits()))
        return false;
      std::optional<uint64_t> bytes;
      if (auto *n = dyn_cast<ConstantInt>(c.getArgOperand(2))) {
        bytes = n->getZExtValue();
        if (!*bytes)
          return true;
      }
      Instruction *site = outer ? outer : &c;
      return (fn->getName() == "memset" ||
              record(spawn, site, state, c.getArgOperand(1), bytes, false, false)) &&
             record(spawn, site, state, c.getArgOperand(0), bytes, true, false);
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
    auto edge = graph.edge(c, name);
    auto op = edge.op;
    bool library = ir::hasLibrarySemantics(*fn);
    if (!fn->isDeclaration() &&
        !(library && (op == ir::SyncOp::MutexInit || ir::outputWithoutCountStore(c, name) ||
                      name.starts_with("pthread_cond_") || ir::returnsFreshBlock(name) ||
                      name == "free" || name == "sleep" || name == "usleep" ||
                      name == "sched_yield")))
      return !name.starts_with("pthread_") && call(*fn, spawn, outer ? outer : &c, state);
    if (name.starts_with("pthread_") && op != ir::SyncOp::Exit && !c.getType()->isIntegerTy(32))
      return false;
    if (op == ir::SyncOp::Create) {
      if (!edge.defaultSpawn())
        return false;
      auto *worker = edge.worker();
      if (!worker || worker->isDeclaration() || worker->isVarArg() || worker->arg_size() > 1 ||
          (worker->arg_size() && !worker->getArg(0)->getType()->isPointerTy()) ||
          !worker->getReturnType()->isPointerTy())
        return false;
      Instruction *site = outer ? outer : &c;
      auto &thread = threads[{spawn, &c, site}];
      if (!thread) {
        Function *root = site->getFunction();
        thread.reset(new Thread{spawn, &c, site, (spawn && spawn->many) || !once(&c, *root)});
      }
      return recordTyped(spawn, site, state, edge.handle, dl.getIntPtrType(c.getContext()),
                         true, false) &&
             scan(*worker, thread.get(), nullptr, {});
    }
    if (op == ir::SyncOp::Join) {
      if (!edge.ignoresResult())
        return false;
      if (!outer)
        noteJoin(c, spawn);
      return true;
    }
    if (name == "__vereda_uninitialised") {
      return c.arg_size() == 1 && c.getType()->isVoidTy() &&
             record(spawn, outer ? outer : &c, state, c.getArgOperand(0),
                    std::nullopt, true, false);
    }
    if (op == ir::SyncOp::MutexInit || op == ir::SyncOp::ModelMutexInit) {
      if (spawn || !c.getType()->isIntegerTy(32) ||
          c.arg_size() != (op == ir::SyncOp::MutexInit ? 2u : 4u) ||
          !isa<ConstantPointerNull>(c.getArgOperand(1)))
        return false;
      auto g = resolveMutex(edge.mutex);
      // Initialising a held mutex releases it in effect: refuse rather
      // than keep the accesses after it protected.
      if (!g) {
        auto objects = pt.targets(c.getArgOperand(0)).objects;
        if (any_of(state.locks.set_bits(), [&](unsigned id) { return is_contained(objects, byId[id].first); }) ||
            !noteUnknownMutex(c, false, state))
          return false;
        if (recording)
          unknownInits.push_back(outer ? outer : &c);
        return true;
      }
      if (state.holds(lockId(*g)))
        return false;
      mutexes.insert(*g);
      if (op == ir::SyncOp::ModelMutexInit) {
        auto *size = dyn_cast<ConstantInt>(c.getArgOperand(2));
        auto *align = dyn_cast<ConstantInt>(c.getArgOperand(3));
        if (!size || !align || size->getValue() != lockWidths.at(*g) ||
            align->getValue() != lockAlignments.at(*g))
          return false;
      }
      if (recording)
        mutexInits.emplace_back(*g, outer ? outer : &c);
      return true;
    }
    if (op == ir::SyncOp::MutexLock || op == ir::SyncOp::MutexUnlock) {
      if (c.arg_size() != 1)
        return false;
      auto g = resolveMutex(edge.mutex);
      if (!g)
        return noteUnknownMutex(c, op == ir::SyncOp::MutexUnlock, state);
      mutexes.insert(*g);
      if (op == ir::SyncOp::MutexLock)
        return state.acquire(lockId(*g));
      if (!state.release(lockId(*g)))
        distrusted.insert(*g);
      return true;
    }
    // Waiting releases the mutex and takes it again: no access lies between.
    if (ir::condWait(op)) {
      auto g = c.arg_size() >= 2 ? resolveMutex(edge.mutex) : std::nullopt;
      if (!g || state.depth)
        return false;
      mutexes.insert(*g);
      if (!state.holds(lockId(*g)))
        distrusted.insert(*g);
      return record(spawn, outer ? outer : &c, state, c.getArgOperand(0), std::nullopt, true,
                    true) &&
             (c.arg_size() == 2 || record(spawn, outer ? outer : &c, state, c.getArgOperand(2),
                                          std::nullopt, false, false));
    }
    if ((op == ir::SyncOp::CondSignal || op == ir::SyncOp::CondBroadcast) && c.arg_size() == 1)
      return record(spawn, outer ? outer : &c, state, c.getArgOperand(0), std::nullopt, true, true);
    if (op == ir::SyncOp::CondInit && c.arg_size() == 2 &&
        isa<ConstantPointerNull>(c.getArgOperand(1)))
      return record(spawn, outer ? outer : &c, state, c.getArgOperand(0), std::nullopt, true,
                    false);
    if (op == ir::SyncOp::MutexTrylock) {
      if (c.arg_size() != 1 || !c.hasOneUse())
        return false;
      auto *cmp = dyn_cast<ICmpInst>(*c.user_begin());
      auto *br = dyn_cast<CondBrInst>(c.getParent()->getTerminator());
      auto g = resolveMutex(edge.mutex);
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
      return !state.holds(lockId(*g));
    }
    if (ir::atomicMarker(op) &&
        (!c.arg_empty() || !c.getType()->isVoidTy()))
      return false;
    if (op == ir::SyncOp::AtomicBegin) {
      ++state.depth;
      return true;
    }
    if (op == ir::SyncOp::AtomicEnd) {
      if (!state.depth)
        return false;
      --state.depth;
      return true;
    }
    if (op == ir::SyncOp::Exit)
      return !state.depth;
    if (ir::returnsFreshBlock(name)) {
      allocators[&c].insert(spawn);
      return c.getType()->isPointerTy();
    }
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
    // An arbitrary pointer has no complete targets, so its use still refuses.
    return (name.starts_with("__VERIFIER_nondet_") && c.arg_empty() &&
            (!c.getType()->isPointerTy() || name.starts_with("__VERIFIER_nondet_uninitialised"))) ||
           ir::endsProcess(name) || isAssertFail(name, c.arg_size()) ||
           is_contained<StringRef>({"__VERIFIER_assert", "__VERIFIER_assume", "sleep", "usleep",
                                    "sched_yield"},
                                   name);
  }

  // Carry protection across CFG edges, keeping the locks held on every path
  // to a block. Direct helpers inherit their caller's state and return
  // theirs. Atomic depth must agree. A helper's accesses occupy its call
  // site in the thread's root function.
  std::optional<Protection> scan(Function &f, const Thread *spawn, Instruction *outer,
                                 const Protection &initial) {
    if (active.contains(&f))
      return std::nullopt;
    Context context{&f, spawn, spawn && !nested ? nullptr : outer, initial};
    auto cached = completed.find(context);
    if (cached != completed.end() && (!recording || cached->second.recorded))
      return cached->second.end;
    if (any_of(f.args(), [](Argument &a) { return a.hasByValAttr(); }))
      return std::nullopt;
    active.insert(&f);
    std::optional<Protection> end;
    // Keep only the locks held on both paths. False if atomic depth differs.
    auto meet = [](Protection &known, const Protection &edge, bool &changed) {
      changed = known.locks.test(edge.locks);
      if (changed) {
        known.locks &= edge.locks;
        known.trim();
      }
      return known.depth == edge.depth;
    };
    // Solve first, including helper transfer functions. Recording revisits
    // only final contexts, once per reachable block, so intermediate meets
    // cannot multiply access pairs or helper traces.
    if (recording && cached == completed.end())
      return std::nullopt;
    Flow &flow = recording ? cached->second : completed[context];
    auto &incoming = flow.incoming;
    SmallVector<BasicBlock *> pending;
    if (recording) {
      for (BasicBlock &bb : f)
        if (incoming.contains(&bb))
          pending.push_back(&bb);
    } else {
      incoming.emplace(&f.getEntryBlock(), initial);
      pending.push_back(&f.getEntryBlock());
    }
    while (!pending.empty()) {
      auto *bb = pending.pop_back_val();
      Protection state = incoming.at(bb);
      for (Instruction &i : *bb) {
        if (!recording && !isa<CallInst>(i))
          continue;
        auto access = [&](Value *ptr, Type *type, bool write) {
          return recordTyped(spawn, outer ? outer : &i, state, ptr, type, write, i.isAtomic());
        };
        if (isa<AllocaInst>(i)) {
          allocators[&i].insert(spawn);
        } else if (auto *l = dyn_cast<LoadInst>(&i)) {
          if (!access(l->getPointerOperand(), l->getType(), false))
            return std::nullopt;
        } else if (auto *s = dyn_cast<StoreInst>(&i)) {
          Type *type = s->getValueOperand()->getType();
          if (!access(s->getPointerOperand(), type, true))
            return std::nullopt;
        } else if (auto *a = dyn_cast<AtomicRMWInst>(&i)) {
          if (!access(a->getPointerOperand(), a->getType(), true))
            return std::nullopt;
        } else if (auto *a = dyn_cast<AtomicCmpXchgInst>(&i)) {
          if (!access(a->getPointerOperand(), a->getCompareOperand()->getType(), true))
            return std::nullopt;
        } else if (auto *c = dyn_cast<CallInst>(&i)) {
          if (!call(*c, spawn, outer, state))
            return std::nullopt;
        } else if (auto *cast = dyn_cast<IntToPtrInst>(&i)) {
          if (!confined(entry, cast, PointerFlow::Number, numericPointers, true))
            return std::nullopt;
        } else if (auto *cast = dyn_cast<PtrToIntInst>(&i)) {
          // A ptrtoaddr exposes no provenance, and an inttoptr is audited above.
          if (!confined(entry, cast->getPointerOperand(), PointerFlow::Number, numericPointers, true))
            return std::nullopt;
        } else if (isa<CallBase>(i) || i.mayReadOrWriteMemory()) {
          return std::nullopt;
        }
      }
      if (recording)
        continue;
      if (isa<ReturnInst>(bb->getTerminator())) {
        bool changed;
        if (!end)
          end = state;
        else if (!meet(*end, state, changed))
          return std::nullopt;
      }
      for (BasicBlock *next : successors(bb)) {
        Protection edge = state;
        if (auto *br = dyn_cast<CondBrInst>(bb->getTerminator()); br) {
          if (auto *cmp = dyn_cast<ICmpInst>(br->getCondition())) {
            if (auto *c = dyn_cast<CallInst>(cmp->getOperand(0));
                c && ir::calledFunction(*c) &&
                ir::syncOp(ir::calledFunction(*c)->getName()) == ir::SyncOp::MutexTrylock) {
              unsigned success = cmp->getPredicate() == ICmpInst::ICMP_EQ ? 0 : 1;
              auto g = resolveMutex(c->getArgOperand(0));
              if (next == br->getSuccessor(success) && g)
                edge.acquire(lockId(*g));
            }
          }
        }
        auto [it, inserted] = incoming.emplace(next, edge);
        if (inserted)
          pending.push_back(next);
        else if (!(it->second == edge)) {
          bool changed;
          if (!meet(it->second, edge, changed))
            return std::nullopt;
          if (changed)
            pending.push_back(next);
        }
      }
    }
    active.erase(&f);
    // Code after a call that never returns is unreachable.
    if (recording)
      flow.recorded = true;
    else
      flow.end = end.value_or(initial);
    return flow.end;
  }

  // Spawns in one block share a successor closure. On a cycle even
  // earlier instructions in that block are reachable on the next visit.
  DenseMap<BasicBlock *, SmallPtrSet<BasicBlock *, 8>> reachable;
  bool afterSpawn(Instruction *spawn, Instruction *site) {
    auto *start = spawn->getParent();
    if (start == site->getParent())
      return cyclic(start) || site == spawn || spawn->comesBefore(site);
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

  // Whether t has ended whenever its parent has. A thread that calls
  // pthread_exit can end without its joins.
  DenseMap<const Thread *, bool> parentCompletion;
  bool endsWithParent(const Thread *t) {
    // The join map is complete before pairwise checks start.
    auto [it, fresh] = parentCompletion.try_emplace(t, false);
    if (fresh)
      it->second = joinedOnReturn(t);
    return it->second;
  }

  bool joinedOnReturn(const Thread *t) {
    auto it = joined.find({t->parent, t->create, t->site});
    Function *leave = entry.getParent()->getFunction("pthread_exit");
    if (it == joined.end() || (leave && !leave->use_empty()))
      return false;
    BasicBlock *join = it->second->getParent();
    if (join == t->create->getParent())
      return true;
    SmallPtrSet<BasicBlock *, 8> seen{join};
    SmallVector<BasicBlock *> work{t->create->getParent()};
    while (!work.empty()) {
      auto *bb = work.pop_back_val();
      if (isa<ReturnInst>(bb->getTerminator()))
        return false;
      for (BasicBlock *next : successors(bb))
        if (seen.insert(next).second)
          work.push_back(next);
    }
    return true;
  }

  // Order both accesses by where they, or the threads that make them, start
  // in their nearest common ancestor, which must be a single execution.
  bool precedes(const Access &a, const Access &b) {
    SmallVector<const Thread *, 4> above{nullptr};
    for (auto *t = b.spawn; t; t = t->parent)
      above.push_back(t);
    const Thread *shared = a.spawn, *first = nullptr;
    while (!is_contained(above, shared)) {
      if (first && !endsWithParent(first))
        return false;
      first = shared;
      shared = shared->parent;
    }
    if (shared && shared->many)
      return false;
    Instruction *start = b.site;
    if (b.spawn != shared) {
      auto *t = b.spawn;
      while (t->parent != shared)
        t = t->parent;
      start = t->site;
    }
    if (!first)
      return b.spawn != shared && !afterSpawn(start, a.site);
    auto it = joined.find({shared, first->create, first->site});
    return it != joined.end() && dom(*it->second->getFunction()).dominates(it->second, start);
  }

  bool safe(const Value *obj, const Access &a, const Access &b, bool threadPrivateLocal) {
    if (disjoint(a.begin, a.end, a.stride, b) || (a.atomic && b.atomic))
      return true;
    if (a.spawn == b.spawn && (!a.spawn || !a.spawn->many || threadPrivateLocal))
      return true;
    if (a.protection.locks.anyCommon(b.protection.locks))
      return true;
    return precedes(a, b) || precedes(b, a);
  }

public:
  Proof(Function &f, ModuleAnalyses &a)
      : entry(f), dl(f.getParent()->getDataLayout()), analyses(a), pt(a.pointsTo(f)) {}

  bool run() {
    if (!pt.valid())
      return false;
    if (Function *create = entry.getParent()->getFunction("pthread_create"))
      nested = any_of(create->users(), [&](User *u) {
        auto *i = dyn_cast<Instruction>(u);
        return !i || i->getFunction() != &entry;
      });
    if (!scan(entry, nullptr, nullptr, {}))
      return false;
    recording = true;
    if (!scan(entry, nullptr, nullptr, {}))
      return false;
    // Every pthread_mutex_init must strictly precede all thread spawns.
    for (auto [m, init] : mutexInits)
      for (auto &[key, thread] : threads)
        if (!thread->parent && afterSpawn(thread->site, init))
          return false;
    // Zero bytes are no C11 mutex: main must have initialised it by a call of
    // its own on every way to the first spawn.
    for (Lock m : mutexes)
      if (c11Locks.contains(m))
        for (auto &[key, thread] : threads)
          if (!thread->parent && none_of(mutexInits, [&](const auto &init) {
                return init.first == m && isMutexInit(*init.second) &&
                       dom(entry).dominates(init.second, thread->site);
              }))
            return false;
    for (Instruction *init : unknownInits)
      for (auto &[key, thread] : threads)
        if (!thread->parent && afterSpawn(thread->site, init))
          return false;
    // Collect any alloca whose address was stored into another object; such a
    // local could be observed by another dynamic thread invocation.
    SmallPtrSet<const Value *, 8> storedLocals;
    for (const auto &[obj, list] : accesses) {
      for (const Value *target : pt.stored(obj).objects)
        if (isa<AllocaInst, CallBase>(target))
          storedLocals.insert(target);
    }
    for (auto &[obj, list] : accesses) {
      // Untrusted releases are known only after all workers have been seen.
      if (!distrusted.empty() || !distrustedObjects.empty())
        for (auto &a : list) {
          for (unsigned id : a.protection.locks.set_bits()) {
            auto lock = byId[id];
            if (distrusted.count(lock) || distrustedObjects.count(lock.first))
              a.protection.locks.reset(id);
          }
          a.protection.trim();
        }
      // A repeated spawn is still checked against itself below.
      llvm::sort(list);
      list.erase(std::unique(list.begin(), list.end()), list.end());
      // Ordinary accesses must not touch synchronization bytes. Distinct
      // data fields in a structure containing a mutex remain ordinary data.
      if (auto *g = dyn_cast<GlobalVariable>(obj))
        for (auto m = mutexes.lower_bound({g, 0}); m != mutexes.end() && m->first == g; ++m)
          for (const Access &a : list)
            if (!disjoint(m->second, m->second + lockWidths.at(*m), 0, a))
              return false;
      for (auto m = unknownMutexes.lower_bound({obj, 0, 0, 0});
           m != unknownMutexes.end() && m->object == obj; ++m)
        for (const Access &a : list)
          if (!disjoint(m->begin, m->end, m->stride, a))
            return false;
      bool threadPrivateLocal = false;
      // Storage a thread creates for itself. Another execution of the same
      // creation reaches it only through a pointer some object holds: a
      // pointer read from unknown contents has no complete targets, and its
      // use has refused the proof already.
      if (!list.empty() && !pt.escaped(obj) && !storedLocals.contains(obj)) {
        const Thread *owner = list[0].spawn;
        threadPrivateLocal = owner && allocators[obj] == std::set<const Thread *>{owner} &&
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

bool collectNumericPointers(const Function &entry, const Value *root,
                            SmallPtrSetImpl<const Value *> &proved) {
  return confined(entry, root, PointerFlow::Number, proved);
}

bool provesRaceFreedom(Function &entry, ModuleAnalyses *shared) {
  if (shared)
    return Proof(entry, *shared).run();
  ModuleAnalyses local;
  return Proof(entry, local).run();
}
} // namespace vereda::analysis
