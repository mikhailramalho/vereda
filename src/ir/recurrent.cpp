#include "ir/recurrent.h"
#include "ir/callee.h"
#include "ir/debug.h"
#include "util/log.h"

#include <llvm/ADT/SCCIterator.h>
#include <llvm/ADT/ScopeExit.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/AttributeMask.h>
#include <llvm/IR/InstIterator.h>

using namespace llvm;

namespace vereda::ir {

void reportRecurrentRefusal(StringRef stage) {
  static thread_local std::string last;
  std::string line;
  raw_string_ostream os(line);
  os << "Repeated-state audit refused the " << stage << ": "
     << (recurrentRefusal.why ? recurrentRefusal.why : "unknown reason");
  if (const Instruction *site = recurrentRefusal.site)
    os << " (" << site->getOpcodeName() << " in " << site->getFunction()->getName() << " at "
       << location(*site).display() << ")";
  recurrentRefusal = {};
  if (line != last)
    util::info() << line << "\n";
  last = line;
}

bool recurrentAllocation(const CallInst &c) {
  const Function *fn = c.getCalledFunction();
  return fn && fn->isDeclaration() && is_contained({"malloc", "calloc"}, fn->getName());
}

bool recurrentAllocationABI(CallInst &c, bool prepared) {
  if (!recurrentAllocation(c))
    return false;
  Function &f = *c.getFunction();
  Function &fn = *c.getCalledFunction();
  const DataLayout &dl = f.getDataLayout();
  unsigned bits = dl.getPointerSizeInBits();
  bool zeroed = fn.getName() == "calloc";
  if ((bits != 32 && bits != 64) ||
      c.getType() != PointerType::get(f.getContext(), 0) ||
      c.getFunctionType() != fn.getFunctionType() || fn.isVarArg() ||
      c.arg_size() != (zeroed ? 2u : 1u) || c.hasOperandBundles() ||
      c.getCallingConv() != CallingConv::C || fn.getCallingConv() != CallingConv::C)
    return false;
  if (any_of(c.args(), [bits](Value *arg) { return !arg->getType()->isIntegerTy(bits); }))
    return false;
  // Do not let a promise on the original allocation erase the null path
  // or change the meaning of a successful return during preparation.
  if (!prepared) {
    AttributeMask result, param;
    result.addAttribute(Attribute::NoAlias).addAttribute(Attribute::NoUndef);
    param.addAttribute(Attribute::NoUndef);
    for (auto attrs : {c.getAttributes(), fn.getAttributes()}) {
      if (attrs.getRetAttrs().removeAttributes(f.getContext(), result).hasAttributes())
        return false;
      for (unsigned i = 0; i < c.arg_size(); ++i)
        if (attrs.getParamAttrs(i).removeAttributes(f.getContext(), param).hasAttributes())
          return false;
      for (Attribute a : attrs.getFnAttrs()) {
        if (a.isStringAttribute() || a.hasAttribute(Attribute::NoUnwind))
          continue;
        if (!a.hasAttribute(Attribute::AllocSize))
          return false;
        auto [first, second] = a.getAllocSizeArgs();
        if (first != 0 || (zeroed ? second != 1 : second.has_value()))
          return false;
      }
    }
  }
  return true;
}

namespace {

// A read observes the union of possible slices. Only a store with a
// unique destination guarantees a write, and only in their intersection.
struct Access {
  const Instruction *site;
  uint64_t begin, end;
  bool read;
};

struct Object {
  uint64_t size = 0, alignment = 1;
  bool initialized = false;
  SmallVector<Access, 4> accesses;
  const CondBrInst *test = nullptr;
  unsigned success = 0;
};

bool allocation(CallInst &c, Object &object, bool prepared) {
  if (!recurrentAllocationABI(c, prepared))
    return false;
  unsigned bits = c.getFunction()->getDataLayout().getPointerSizeInBits();
  bool zeroed = c.getCalledFunction()->getName() == "calloc";
  uint64_t size = 1, max = (uint64_t(1) << (bits - 1)) - 1;
  for (Value *arg : c.args()) {
    auto *n = dyn_cast<ConstantInt>(arg);
    if (!n || n->isZero() || n->getZExtValue() > max / size)
      return false;
    size *= n->getZExtValue();
  }
  object.size = size;
  object.alignment = 16; // Walk::allocateHeap
  object.initialized = zeroed;
  return true;
}

// Nonnegative indices bound every intermediate address, even before
// preparation strips inbounds. A variable stride must preserve alignment.
// past tells whether an index passes the end of an array it names.
bool offset(const GEPOperator *gep, const DataLayout &dl, uint64_t align,
            uint64_t &first, uint64_t &last, bool &past) {
  unsigned bits = dl.getIndexTypeSizeInBits(gep->getType());
  if (!gep->getType()->isPointerTy() || !bits || bits > 64 || gep->getInRange() ||
      !recurrentRecord(gep->getSourceElementType()))
    return false;
  uint64_t max = (uint64_t(1) << (bits - 1)) - 1;
  Type *outer = nullptr; // what the index selects from; the first one steps
  for (auto it = gep_type_begin(gep), end = gep_type_end(gep);
       it != end; ++it) {
    llvm::scope_exit descend([&] { outer = it.getIndexedType(); });
    if (StructType *record = it.getStructTypeOrNull()) {
      uint64_t field = dl.getStructLayout(record)->getElementOffset(
          cast<ConstantInt>(it.getOperand())->getZExtValue());
      if (last > max || field > max - last)
        return false;
      first += field;
      last += field;
      continue;
    }
    uint64_t stride = dl.getTypeAllocSize(it.getIndexedType());
    Value *index = it.getOperand();
    uint64_t n;
    auto *c = dyn_cast<ConstantInt>(index);
    if (c) {
      if (c->isNegative() || c->getValue().getActiveBits() >= bits)
        return false;
      n = c->getZExtValue();
    } else {
      // A mask bounds the unsigned index independently of the current
      // iteration. It must also be nonnegative after GEP sign extension.
      unsigned width = index->getType()->getIntegerBitWidth();
      if (auto *z = dyn_cast<ZExtInst>(index))
        index = z->getOperand(0);
      auto *op = dyn_cast<BinaryOperator>(index);
      auto *mask = op && op->getOpcode() == Instruction::And
                       ? dyn_cast<ConstantInt>(op->getOperand(1))
                       : nullptr;
      if (!mask || mask->getValue().getActiveBits() >= std::min(width, bits) ||
          stride % align)
        return false;
      n = mask->getZExtValue();
    }
    past |= outer && n >= cast<ArrayType>(outer)->getNumElements();
    if (last > max || (stride && n > (max - last) / stride))
      return false;
    if (c)
      first += n * stride;
    last += n * stride;
  }
  return true;
}

bool validAccesses(const Instruction *root, const Object &object, const DominatorTree &dt) {
  auto *a = dyn_cast<AllocaInst>(root);
  auto &accesses = object.accesses;
  SmallVector<const Instruction *, 2> ends;
  const Instruction *start = nullptr;
  if (a) {
    for (const User *u : a->users())
      if (auto *marker = dyn_cast<LifetimeIntrinsic>(u)) {
        if (marker->getIntrinsicID() == Intrinsic::lifetime_start) {
          if (start || marker->getParent() != a->getParent())
            return false;
          start = marker;
        } else
          ends.push_back(marker);
      }
  } else {
    // The null arm is a real execution. Neither a dereference nor a
    // prepared-IR nonnull promise is a witness to allocation success.
    if (!object.test)
      return false;
    BasicBlockEdge ok(object.test->getParent(), object.test->getSuccessor(object.success));
    for (auto it = scc_begin(root->getFunction()); !it.isAtEnd(); ++it)
      if (it.hasCycle())
        for (const BasicBlock *bb : *it)
          if (bb == root->getParent() || !dt.dominates(ok, bb))
            return false;
    for (auto &access : accesses)
      if (!dt.dominates(ok, access.site->getParent()))
        return false;
    if (object.initialized)
      return true;
  }
  // An end on an exit path is fine. Reject an end on any cycle or
  // with a path to another access, including later in its own block.
  SmallPtrSet<const BasicBlock *, 16> expired;
  SmallVector<const BasicBlock *, 16> work;
  for (auto *end : ends) {
    if (!start || !dt.dominates(start, end))
      return false;
    append_range(work, successors(end->getParent()));
  }
  while (!work.empty()) {
    const BasicBlock *bb = work.pop_back_val();
    if (expired.insert(bb).second)
      append_range(work, successors(bb));
  }
  for (auto *end : ends)
    if (expired.contains(end->getParent()))
      return false;
  for (auto &access : accesses) {
    if ((start && !dt.dominates(start, access.site)) ||
        expired.contains(access.site->getParent()))
      return false;
    for (auto *end : ends)
      if (end->getParent() == access.site->getParent() && end->comesBefore(access.site))
        return false;
    if (!access.read)
      continue;
    uint64_t covered = access.begin;
    while (covered < access.end) {
      uint64_t next = covered;
      for (auto &write : accesses)
        if (!write.read &&
            write.begin <= covered && write.end > next && dt.dominates(write.site, access.site))
          next = write.end;
      if (next == covered)
        return false;
      covered = next;
    }
  }
  return true;
}

// Whether each access finds the local live, and each read finds its bytes
// written since the latest start of the local's lifetime, on every path. With
// arbitrary, a read may also find a local never written since the function was
// entered, whose one arbitrary value nondetLocals stores; never a value from
// a lifetime that has ended. As liveWhenAccessed judges a promoted local.
bool validPlace(const AllocaInst &a, const Object &object, bool arbitrary) {
  enum : uint8_t { Dead = 1, Never = 2, Written = 4, Stale = 8 };
  using Use = std::pair<const Instruction *, const Access *>; // no access: a marker
  DenseMap<const BasicBlock *, SmallVector<Use, 4>> uses;
  bool marked = false;
  for (const User *u : a.users())
    if (auto *marker = dyn_cast<LifetimeIntrinsic>(u)) {
      marked = true;
      uses[marker->getParent()].push_back({marker, nullptr});
    }
  // Each range that is read, and none at all for the lifetime alone.
  DenseSet<std::pair<uint64_t, uint64_t>> ranges{{0, 0}};
  for (const Access &access : object.accesses) {
    uses[access.site->getParent()].push_back({access.site, &access});
    if (access.read)
      ranges.insert({access.begin, access.end});
  }
  for (auto &[bb, sites] : uses)
    stable_sort(sites, [](auto &x, auto &y) {
      return x.first != y.first && x.first->comesBefore(y.first);
    });
  const BasicBlock *entry = &a.getFunction()->getEntryBlock();
  return all_of(ranges, [&](auto range) {
    auto [begin, end] = range;
    DenseMap<const BasicBlock *, uint8_t> in{{entry, marked ? Dead | Never : Never}};
    SmallVector<const BasicBlock *, 16> work{entry};
    while (!work.empty()) {
      const BasicBlock *bb = work.pop_back_val();
      uint8_t s = in.lookup(bb);
      if (auto found = uses.find(bb); found != uses.end())
        for (auto [site, access] : found->second) {
          if (!access) {
            if (cast<IntrinsicInst>(site)->getIntrinsicID() == Intrinsic::lifetime_start)
              s = (s & Never) | (s & (Written | Stale) ? Stale : 0);
            else
              s |= Dead;
            continue;
          }
          if (s & Dead)
            return false;
          if (access->read && access->begin < end && begin < access->end &&
              ((s & Stale) || (!arbitrary && s != Written)))
            return false;
          if (!access->read && access->begin <= begin && access->end >= end && begin < end)
            s = Written;
        }
      for (const BasicBlock *succ : successors(bb))
        if (uint8_t &old = in[succ]; (old | s) != old) {
          old |= s;
          work.push_back(succ);
        }
    }
    return true;
  });
}

// Whether nondetLocals gives every byte that can be read a value.
bool arbitraryValue(Type *type) {
  auto *record = dyn_cast<StructType>(type);
  return record ? all_of(record->elements(), arbitraryValue) : type->isIntegerTy();
}

// A pointer slot may only be read and written as a whole pointer. Its
// initializer and ALL stores (also in callees) contribute alternatives.
// The address computation itself may read another slot. Such loads are
// separate instructions and therefore get snapshots of their own.
struct Audit {
  const DataLayout &dl;
  RecurrentMemory &plan;
  DenseMap<const Instruction *, Object> objects;
  DenseMap<const Function *, SmallVector<const CallInst *, 2>> callers;
  DenseMap<const Value *, SmallVector<const Value *, 2>> sources;

  Audit(const DataLayout &dl, RecurrentMemory &plan) : dl(dl), plan(plan) {}

  struct Target {
    const Value *root;
    const Instruction *site;
    uint64_t first, last;
    bool past = false;
  };
  using Targets = SmallVector<Target, 2>;

  bool wholeBytes(Type *type) const {
    while (auto *array = dyn_cast<ArrayType>(type))
      type = array->getElementType();
    if (auto *record = dyn_cast<StructType>(type))
      return all_of(record->elements(), [&](Type *field) { return wholeBytes(field); });
    return dl.getTypeAllocSizeInBits(type) == type->getIntegerBitWidth();
  }

  bool place(const Value *p, const Instruction *use, uint64_t align, Targets &targets) {
    unsigned budget = 512;
    return resolve(p, use, align, targets, budget, 0);
  }

  bool resolve(const Value *p, const Instruction *use, uint64_t align, Targets &targets,
               unsigned &budget, unsigned depth) {
    if (depth > 32)
      return false;
    SmallVector<Target, 4> todo{{p, use, 0, 0, false}};
    // A cycle or too many alternatives refuses the entire proof. Never
    // retain a proper subset, even for an apparently unreachable arm.
    while (!todo.empty()) {
      auto [v, site, first, last, past] = todo.pop_back_val();
      if (!budget-- || !v || !v->getType()->isPointerTy() || v->getType()->getPointerAddressSpace())
        return false;
      auto push = [&](const Value *value) { todo.push_back({value, site, first, last, past}); };
      if (auto *gep = dyn_cast<GEPOperator>(v)) {
        if (!offset(gep, dl, align, first, last, past))
          return false;
        push(gep->getPointerOperand());
      } else if (auto *sel = dyn_cast<SelectInst>(v)) {
        push(sel->getTrueValue());
        push(sel->getFalseValue());
      } else if (auto *phi = dyn_cast<PHINode>(v)) {
        if (!phi->getNumIncomingValues())
          return false;
        for (const Value *arg : phi->incoming_values())
          push(arg);
      } else if (auto *arg = dyn_cast<Argument>(v)) {
        auto it = callers.find(arg->getParent());
        if (it == callers.end())
          return false;
        for (auto *c : it->second)
          todo.push_back({c->getArgOperand(arg->getArgNo()), c, first, last, past});
      } else if (auto *ld = dyn_cast<LoadInst>(v)) {
        Targets slots;
        if (!resolve(ld->getPointerOperand(), site, 1, slots, budget, depth + 1))
          return false;
        for (auto slot : slots) {
          if (slot.last)
            return false;
          bool found = false;
          if (auto *g = dyn_cast<GlobalVariable>(slot.root); g && g->hasInitializer()) {
            push(g->getInitializer());
            found = true;
          }
          if (auto it = sources.find(slot.root); it != sources.end()) {
            for (auto *source : it->second)
              push(source);
            found = true;
          }
          if (!found)
            return false;
        }
      } else if (isa<GlobalVariable>(v) || (isa<Instruction>(v) && objects.count(cast<Instruction>(v))))
        targets.push_back({v, site, first, last, past});
      else
        return false;
    }
    return !targets.empty();
  }

  bool access(Instruction &inst, Value *p, Type *ty, uint64_t align) {
    auto *store = dyn_cast<StoreInst>(&inst);
    bool slot = ty && ty->isPointerTy();
    if (ty && (slot ? ty->getPointerAddressSpace() != 0 : !ty->isIntegerTy()))
      return false;
    uint64_t bytes = ty ? dl.getTypeStoreSize(ty) : 0;
    Targets targets;
    if (!place(p, &inst, align, targets))
      return false;
    for (auto [root, site, first, last, past] : targets) {
      uint64_t size, alignment;
      Type *type = nullptr;
      if (auto *g = dyn_cast<GlobalVariable>(root)) {
        type = g->getValueType();
        if (!g->hasInitializer() || g->isThreadLocal() || g->isExternallyInitialized() ||
            (store && g->isConstant()) ||
            (type->isPointerTy() && !isa<GlobalVariable>(g->getInitializer())) ||
            (!type->isPointerTy() && (!recurrentIntegerObject(type) ||
                                      !recurrentInitialiser(g->getInitializer()))))
          return false;
        size = dl.getTypeAllocSize(type);
        alignment = g->getAlign().value_or(dl.getABITypeAlign(type)).value();
      } else {
        auto *local = cast<Instruction>(root);
        if (local->getFunction() != site->getFunction())
          return false;
        auto &object = objects.find(local)->second;
        size = object.size;
        alignment = object.alignment;
        if (auto *a = dyn_cast<AllocaInst>(root))
          type = a->getAllocatedType();
        // An index past an array member reaches the next one in memory only.
        if (past && type && !recurrentIntegerObject(type))
          return false;
        // A callee may not execute its store. It cannot justify the
        // caller's initialization, even when the call dominates a load.
        if (!ty)
          object.accesses.push_back({site, 0, 0, false});
        else if (!store)
          object.accesses.push_back({site, first, last + bytes, true});
        else if (site == &inst && targets.size() == 1)
          object.accesses.push_back({site, last, first + bytes, false});
        else
          object.accesses.push_back({site, 0, 0, false});
      }
      if (last > size || bytes > size - last || first % align || alignment < align)
        return false;
      // A slot can be read through a chain of placed pointers, but
      // stores must name it directly so sources contains every alternative.
      if (slot != (type && type->isPointerTy()) ||
          (slot && (type != ty || last || (store && p != root))))
        return false;
      // A standalone i1 flag (including the destructor guard) is fully
      // defined by a matching i1 store. Never treat that bit as a byte
      // of initialization for a wider read, even through another alias.
      bool flag = type && type->isIntegerTy(1) && ty == type && p == root;
      if (ty && !slot && !flag && ty->getIntegerBitWidth() % 8)
        return false;
      if (type && !slot && !flag) {
        if (!wholeBytes(type))
          return false;
      }
      if (ty)
        plan[&inst].push_back({root, first, last + bytes});
    }
    return true;
  }

  bool test(ICmpInst &cmp) {
    if (cmp.getOperand(0)->getType()->isIntegerTy())
      return true;
    if (!cmp.isEquality() || !cmp.hasOneUse())
      return false;
    auto *br = dyn_cast<CondBrInst>(*cmp.user_begin());
    if (!br || br->getSuccessor(0) == br->getSuccessor(1))
      return false;
    unsigned null = isa<ConstantPointerNull>(cmp.getOperand(0)) ? 0 : 1;
    if (!isa<ConstantPointerNull>(cmp.getOperand(null)))
      return false;
    const auto *p = cmp.getOperand(1 - null);
    // A null test of an offset, join, or possibly overwritten slot
    // does not establish success for an allocation.
    if (auto *ld = dyn_cast<LoadInst>(p)) {
      auto *slot = ld->getPointerOperand();
      auto it = sources.find(slot);
      if (!isa<AllocaInst>(slot) || it == sources.end() || it->second.size() != 1)
        return false;
      p = it->second.front();
    }
    auto *call = dyn_cast<CallInst>(p);
    if (!call || !objects.count(call) || call->getFunction() != cmp.getFunction())
      return false;
    auto &object = objects[call];
    object.test = br;
    object.success = cmp.getPredicate() == ICmpInst::ICMP_EQ;
    return true;
  }
};

} // namespace

bool recurrentMemory(Function &entry, const DenseMap<Function *, bool> &functions,
                     bool prepared, RecurrentMemory &plan, bool places) {
  plan.clear();
  const DataLayout &dl = entry.getDataLayout();
  Audit audit{dl, plan};
  SmallVector<Instruction *, 32> work;
  for (auto [f, admitted] : functions) {
    if (!admitted)
      return false;
    DominatorTree dt(*f);
    for (Instruction &i : instructions(f)) {
      if (prepared && !dt.isReachableFromEntry(i.getParent()))
        continue;
      work.push_back(&i);
      if (auto *a = dyn_cast<AllocaInst>(&i)) {
        Type *type = a->getAllocatedType();
        if (!a->isStaticAlloca() || a->getAddressSpace() ||
            a->isUsedWithInAlloca() || a->isSwiftError() ||
            (!type->isPointerTy() &&
             !(places ? recurrentRecord(type) : recurrentIntegerObject(type))))
          return recurrentRefuse("local of a struct, float or other type", &i);
        auto &object = audit.objects[a];
        // Clang spells alloca(sizeof(T)) as multiple bytes. Require the
        // same complete initialization and bounds checks as for [N x i8].
        auto *count = cast<ConstantInt>(a->getArraySize());
        if (!count->isOne() &&
            (!type->isIntegerTy(8) || count->isZero() || count->getValue().ugt(4096)))
          return recurrentRefuse("stack array of a counted type", &i);
        object.size = dl.getTypeAllocSize(type) * count->getZExtValue();
        object.alignment = a->getAlign().value();
      } else if (auto *st = dyn_cast<StoreInst>(&i)) {
        if (st->getValueOperand()->getType()->isPointerTy())
          audit.sources[st->getPointerOperand()].push_back(st->getValueOperand());
      } else if (auto *c = dyn_cast<CallInst>(&i)) {
        if (recurrentAllocation(*c)) {
          if (f != &entry || !allocation(*c, audit.objects[c], prepared))
            return recurrentRefuse(f != &entry ? "allocation outside the entry function"
                                               : "allocation of unknown size or type",
                                   &i);
        } else if (auto *fn = calledFunction(*c); fn && !fn->isDeclaration())
          audit.callers[fn].push_back(c);
        else if (auto *m = dyn_cast<MemIntrinsic>(c)) {
          auto *a = cast<AllocaInst>(m->getRawDest());
          audit.objects[a].accesses.push_back({c, 0, dl.getTypeAllocSize(a->getAllocatedType()), false});
        }
      }
    }
  }

  for (auto *i : work) {
    if (auto *ld = dyn_cast<LoadInst>(i)) {
      if (!ld->isSimple() || !audit.access(*ld, ld->getPointerOperand(), ld->getType(),
                                          ld->getAlign().value()))
        return recurrentRefuse("load from an unresolved or non-integer place", i);
    } else if (auto *st = dyn_cast<StoreInst>(i)) {
      Value *v = st->getValueOperand();
      if (!st->isSimple() || !audit.access(*st, st->getPointerOperand(), v->getType(),
                                          st->getAlign().value()))
        return recurrentRefuse("store to an unresolved or non-integer place", i);
      if (v->getType()->isPointerTy()) {
        Audit::Targets targets;
        if (!audit.place(v, st, 1, targets))
          return recurrentRefuse("stored pointer of unknown target", i);
        for (auto target : targets)
          if (!isa<GlobalVariable>(target.root) && isa<GlobalVariable>(st->getPointerOperand()))
            // No frame or allocation escapes into a persistent slot.
            return recurrentRefuse("local address stored in a global", i);
      }
    } else if (auto *gep = dyn_cast<GetElementPtrInst>(i)) {
      if (!audit.access(*gep, gep, nullptr, 1))
        return recurrentRefuse("address of unknown base or unbounded index", i);
    } else if (auto *cmp = dyn_cast<ICmpInst>(i)) {
      if (!audit.test(*cmp))
        return recurrentRefuse("pointer comparison", i);
    } else if (auto *ret = dyn_cast<ReturnInst>(i)) {
      if (ret->getReturnValue() && ret->getReturnValue()->getType()->isPointerTy())
        return recurrentRefuse("returned pointer", i);
    }
  }
  for (auto [f, admitted] : functions) {
    DominatorTree dt(*f);
    for (Instruction &i : instructions(f)) {
      auto it = audit.objects.find(&i);
      if (it == audit.objects.end())
        continue;
      // Scalar spills are promoted only after writtenBeforeRead and
      // liveWhenAccessed have checked all paths, including disjoint arms.
      auto *a = dyn_cast<AllocaInst>(&i);
      bool array = !a || a->isArrayAllocation() || a->getAllocatedType()->isArrayTy();
      if (!prepared && !array && (!places || recurrentSlot(*a)))
        continue;
      if (array || !places
              ? !validAccesses(&i, it->second, dt)
              : !validPlace(*a, it->second, !prepared && arbitraryValue(a->getAllocatedType())))
        return recurrentRefuse("object read before it is written, or after its lifetime", &i);
    }
  }
  return true;
}

DenseSet<const Value *> recurrentDeciding(const DenseMap<Function *, bool> &functions,
                                          const RecurrentMemory &plan) {
  DenseMap<const Function *, SmallVector<const CallInst *, 2>> callers;
  DenseMap<const Value *, SmallVector<std::pair<const StoreInst *, RecurrentRange>, 4>> stores;
  SmallVector<const Value *, 32> work;
  for (auto [f, admitted] : functions)
    for (const Instruction &i : instructions(f)) {
      if (auto *st = dyn_cast<StoreInst>(&i)) {
        work.push_back(st->getPointerOperand());
        if (auto it = plan.find(st); it != plan.end())
          for (const RecurrentRange &range : it->second)
            stores[range.root].push_back({st, range});
      } else if (auto *c = dyn_cast<CallInst>(&i); c && functions.contains(calledFunction(*c)))
        callers[calledFunction(*c)].push_back(c);
      else if (isa<CallInst>(i) || (i.isTerminator() && !isa<ReturnInst>(i)))
        append_range(work, i.operands());
    }
  DenseSet<const Value *> deciding;
  while (!work.empty()) {
    const Value *v = work.pop_back_val();
    if (!isa<Instruction, Argument>(v) || !deciding.insert(v).second)
      continue;
    if (auto *arg = dyn_cast<Argument>(v)) {
      for (const CallInst *c : callers.lookup(arg->getParent()))
        work.push_back(c->getArgOperand(arg->getArgNo()));
      continue;
    }
    auto *i = cast<Instruction>(v);
    if (auto *c = dyn_cast<CallInst>(i); c && functions.contains(calledFunction(*c))) {
      for (const BasicBlock &bb : *calledFunction(*c))
        if (auto *ret = dyn_cast<ReturnInst>(bb.getTerminator()))
          append_range(work, ret->operands());
      continue;
    }
    append_range(work, i->operands());
    if (auto it = plan.find(i); isa<LoadInst>(i) && it != plan.end())
      for (const RecurrentRange &read : it->second)
        for (auto &[st, written] : stores.lookup(read.root))
          if (written.begin < read.end && read.begin < written.end)
            work.push_back(st->getValueOperand());
  }
  return deciding;
}
} // namespace vereda::ir
