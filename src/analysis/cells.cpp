#include "analysis/cells.h"
#include "ir/callee.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/Sequence.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <map>
#include <optional>

using namespace llvm;

namespace vereda::analysis {

// An address used as a stored value escapes, even in a simple store.
static Type *scalarAccess(const Value *address, const User *user) {
  Type *type = nullptr;
  if (auto *load = dyn_cast<LoadInst>(user);
      load && load->isSimple() && load->getPointerOperand() == address)
    type = load->getType();
  else if (auto *store = dyn_cast<StoreInst>(user);
           store && store->isSimple() && store->getPointerOperand() == address)
    type = store->getValueOperand()->getType();
  return type && type->isIntegerTy() ? type : nullptr;
}

bool privateScalarCell(const Value &root) {
  auto *a = dyn_cast<AllocaInst>(&root);
  auto *g = dyn_cast<GlobalVariable>(&root);
  if (!g && (!a || !a->isStaticAlloca() || a->isArrayAllocation()))
    return false;
  Type *type = g ? g->getValueType() : a->getAllocatedType();
  return type->isIntegerTy() && all_of(root.users(), [&](const User *user) {
    return (a && isa<LifetimeIntrinsic>(user)) || scalarAccess(&root, user) == type;
  });
}

// The walker gives these calls fresh objects (possibly null). Free changes
// liveness only. Neither writes bytes of an existing object.
static bool heapCall(const CallBase &call) {
  auto *f = call.getCalledFunction();
  if (!f || !f->isDeclaration() || !isa<CallInst>(call) || call.hasOperandBundles())
    return false;
  if (f->getName() == "free")
    return call.getType()->isVoidTy() && call.arg_size() == 1 &&
           call.getArgOperand(0)->getType()->isPointerTy();
  return call.getType()->isPointerTy() &&
         ((f->getName() == "malloc" && call.arg_size() == 1) ||
          (f->getName() == "calloc" && call.arg_size() == 2)) &&
         all_of(call.args(), [](Value *v) { return v->getType()->isIntegerTy(); });
}

// Audit every destination together. A tracked integer cell cannot flow
// through a phi, select or pointer store because its own use audit rejects
// those edges. The same holds for the pointer slots audited below. Thus
// by induction on writes, each slot still contains an audited pointer at
// every reload, and indirect stores cannot clobber either kind of cell.
static bool separatedStores(SmallVectorImpl<Value *> &work) {
  SmallPtrSet<Value *, 32> seen;
  SmallPtrSet<GlobalVariable *, 8> slots;
  while (!work.empty()) {
    Value *p = work.pop_back_val();
    if (!seen.insert(p).second)
      continue;
    if (!p->getType()->isPointerTy() || p->getType()->getPointerAddressSpace())
      return false;
    if (isa<GlobalVariable, AllocaInst, ConstantPointerNull>(p))
      continue;
    if (auto *c = dyn_cast<CallBase>(p); c && heapCall(*c))
      continue;
    if (auto *g = dyn_cast<GEPOperator>(p)) {
      // Memory::advance changes only the offset, even on wraparound.
      work.push_back(g->getPointerOperand());
      continue;
    }
    if (auto *phi = dyn_cast<PHINode>(p)) {
      for (Value *v : phi->incoming_values())
        work.push_back(v);
      continue;
    }
    if (auto *sel = dyn_cast<SelectInst>(p)) {
      work.push_back(sel->getTrueValue());
      work.push_back(sel->getFalseValue());
      continue;
    }

    auto *load = dyn_cast<LoadInst>(p);
    if (!load || !load->isSimple())
      return false;
    auto *slot = load->getPointerOperand();
    auto *global = dyn_cast<GlobalVariable>(slot);
    auto *local = dyn_cast<AllocaInst>(slot);
    if (global) {
      if (!slots.insert(global).second)
        continue;
      if (!global->hasInitializer() || global->isExternallyInitialized() ||
          global->isThreadLocal() || global->getValueType() != p->getType() ||
          !isa<GlobalVariable, ConstantPointerNull>(global->getInitializer()))
        return false;
      work.push_back(global->getInitializer());
    } else if (!local || !local->isStaticAlloca() || local->isArrayAllocation() ||
               local->getAllocatedType() != p->getType())
      return false;

    bool initialized = global;
    for (User *u : slot->users()) {
      if (auto *l = dyn_cast<LoadInst>(u); l && l->isSimple() && l->getType() == p->getType())
        continue;
      auto *s = dyn_cast<StoreInst>(u);
      if (!s || !s->isSimple() || s->getPointerOperand() != slot ||
          s->getValueOperand() == slot || s->getValueOperand()->getType() != p->getType())
        return false;
      if (local && s->getParent()->isEntryBlock() &&
          (s->getParent() != load->getParent() || s->comesBefore(load)))
        initialized = true;
      // A GEP off a null base can become an integer address when spilled.
      // Admit only complete object pointers or null across a reload.
      auto *v = s->getValueOperand();
      if (!isa<GlobalVariable, AllocaInst, ConstantPointerNull, CallBase>(v))
        return false;
      work.push_back(v);
    }
    if (!initialized)
      return false;
  }
  return true;
}

// These modeled calls do not write program bytes. Lifetime starts on a
// tracked local are admitted below only in the function entry block.
static bool marker(const CallBase &call) {
  auto *f = call.getCalledFunction();
  return f && f->isDeclaration() &&
      (f->getName() == "__vereda_uninitialised" ||
       f->getIntrinsicID() == Intrinsic::lifetime_start ||
       f->getIntrinsicID() == Intrinsic::lifetime_end);
}

void privateScalarCells(Function &f, DominatorTree &dt, function_ref<bool(Instruction &)> total,
                        function_ref<void(ScalarCell)> visit) {
  const DataLayout &dl = f.getDataLayout();
  if (!f.getParent()->getModuleInlineAsm().empty())
    return;
  SmallVector<Value *> destinations;
  for (Function &fn : *f.getParent())
    for (Instruction &i : instructions(fn)) {
      if (auto *call = dyn_cast<CallBase>(&i)) {
        auto *callee = call->getCalledFunction();
        if (call->isInlineAsm() ||
            ((!callee || callee->isDeclaration()) && !total(i) && !marker(*call) &&
             !heapCall(*call)))
          return;
        continue;
      }
      if (!i.mayWriteToMemory())
        continue;
      auto *store = dyn_cast<StoreInst>(&i);
      if (!store)
        return;
      destinations.push_back(store->getPointerOperand());
    }
  if (!separatedStores(destinations))
    return;
  SmallVector<Value *> roots;
  for (GlobalVariable &g : f.getParent()->globals())
    if (!g.isThreadLocal() && !g.isExternallyInitialized())
      roots.push_back(&g);
  for (Instruction &i : instructions(f))
    if (auto *a = dyn_cast<AllocaInst>(&i); a && a->isStaticAlloca())
      roots.push_back(a);
  for (Value *root : roots) {
    if (root->getType()->getPointerAddressSpace())
      continue;
    std::optional<TypeSize> rootBytes;
    if (auto *g = dyn_cast<GlobalVariable>(root)) {
      if (!g->hasInitializer())
        continue;
      rootBytes = dl.getTypeAllocSize(g->getValueType());
    } else {
      rootBytes = cast<AllocaInst>(root)->getAllocationSize(dl);
    }
    if (!rootBytes || rootBytes->isScalable())
      continue;
    uint64_t totalSize = rootBytes->getFixedValue();

    // Map byte offset -> (type, loads, stores) for this root object.
    struct Slot {
      Type *type = nullptr;
      uint64_t bytes = 0;
      SmallVector<LoadInst *> loads;
      SmallVector<StoreInst *> stores;
    };
    std::map<int64_t, Slot> slots;
    SmallVector<std::pair<Value *, int64_t>, 8> work{{root, 0}};
    SmallPtrSet<Value *, 8> seen;
    SmallVector<CallBase *, 4> lifetimeStarts;
    bool valid = true;
    while (valid && !work.empty()) {
      auto [p, off] = work.pop_back_val();
      if (!seen.insert(p).second)
        continue;
      for (User *u : p->users()) {
        if (auto *g = dyn_cast<GEPOperator>(u)) {
          APInt delta(dl.getIndexTypeSizeInBits(g->getType()), 0);
          if (g->accumulateConstantOffset(dl, delta)) {
            work.push_back({cast<Value>(u), int64_t(uint64_t(off) + delta.getSExtValue())});
            continue;
          }
        }
        if (auto *c = dyn_cast<CallBase>(u); c && marker(*c) &&
            isa<AllocaInst>(root) && c->getFunction() == &f &&
            (c->getCalledFunction()->getIntrinsicID() != Intrinsic::lifetime_start ||
             c->getParent() == &f.getEntryBlock())) {
          if (c->getCalledFunction()->getIntrinsicID() == Intrinsic::lifetime_start)
            lifetimeStarts.push_back(c);
          continue;
        }
        auto *i = dyn_cast<Instruction>(u);
        Type *ty = scalarAccess(p, u);
        if (!ty || i->getFunction() != &f || off < 0) {
          valid = false;
          break;
        }
        TypeSize sz = dl.getTypeStoreSize(ty);
        if (sz.isScalable() || uint64_t(off) > totalSize ||
            sz.getFixedValue() > totalSize - uint64_t(off)) {
          valid = false;
          break;
        }
        Slot &slot = slots[off];
        if (slot.type && slot.type != ty) {
          valid = false;
          break;
        }
        slot.type = ty;
        slot.bytes = sz.getFixedValue();
        if (auto *load = dyn_cast<LoadInst>(i))
          slot.loads.push_back(load);
        else
          slot.stores.push_back(cast<StoreInst>(i));
      }
    }
    if (!valid || slots.empty())
      continue;
    // Reject any overlapping cells within the object.
    uint64_t prevEnd = 0;
    for (const auto &[off, slot] : slots) {
      if (uint64_t(off) < prevEnd) {
        valid = false;
        break;
      }
      prevEnd = uint64_t(off) + slot.bytes;
    }
    if (!valid)
      continue;
    for (auto &[off, slot] : slots) {
      if (slot.loads.empty())
        continue;
      if (!all_of(lifetimeStarts, [&](CallBase *c) {
            return all_of(slot.stores, [&](StoreInst *s) { return dt.dominates(c, s); });
          }))
        continue;
      visit({root, off, slot.type, std::move(slot.stores), std::move(slot.loads)});
    }
  }
}

Constant *initialField(GlobalVariable &global, uint64_t offset, Type *type) {
  const DataLayout &dl = global.getDataLayout();
  Constant *value = global.getInitializer();
  while (value && value->getType() != type) {
    Type *t = value->getType();
    if (auto *s = dyn_cast<StructType>(t)) {
      const StructLayout *layout = dl.getStructLayout(s);
      if (offset >= layout->getSizeInBytes())
        return nullptr;
      unsigned i = layout->getElementContainingOffset(offset);
      offset -= layout->getElementOffset(i);
      value = value->getAggregateElement(i);
    } else if (auto *a = dyn_cast<ArrayType>(t)) {
      uint64_t bytes = dl.getTypeAllocSize(a->getElementType());
      if (!bytes || offset / bytes >= a->getNumElements())
        return nullptr;
      value = value->getAggregateElement(unsigned(offset / bytes));
      offset %= bytes;
    } else
      return nullptr;
  }
  return offset ? nullptr : value;
}


// Follows every use of the object's address. It must reach only simple loads
// and stores, so nothing else has the address. A load at a variable offset
// changes nothing; a store there may change any cell.
static void addCells(GlobalVariable &g, std::vector<Cell> &out) {
  const DataLayout &dl = g.getDataLayout();
  TypeSize size = dl.getTypeAllocSize(g.getValueType());
  if (size.isScalable())
    return;
  using Extent = std::pair<uint64_t, Type *>;
  std::map<std::pair<uint64_t, unsigned>, Cell> cells;
  DenseMap<uint64_t, Extent> written; // by byte; no type if stores overlap
  SmallVector<std::pair<uint64_t, StoreInst *>> stores;
  SmallVector<std::pair<Value *, std::optional<uint64_t>>> work{{&g, 0}};
  while (!work.empty()) {
    auto [address, offset] = work.pop_back_val();
    // Whether the access is at a known place in the object.
    auto inside = [&, offset = offset](Type *type) {
      TypeSize bytes = dl.getTypeStoreSize(type);
      return offset && !bytes.isScalable() && *offset <= size && bytes <= size - *offset;
    };
    for (Use &use : address->uses()) {
      User *user = use.getUser();
      if (auto *gep = dyn_cast<GEPOperator>(user); gep && gep->getType()->isPointerTy()) {
        APInt step(dl.getIndexSizeInBits(0), 0);
        std::optional<uint64_t> to;
        if (offset && gep->accumulateConstantOffset(dl, step))
          to = *offset + step.getSExtValue();
        work.push_back({gep, to});
      } else if (auto *load = dyn_cast<LoadInst>(user); load && load->isSimple()) {
        auto *type = dyn_cast<IntegerType>(load->getType());
        if (!type || type->getBitWidth() % 8 || !inside(type))
          continue;
        auto [it, fresh] = cells.try_emplace({*offset, type->getBitWidth()});
        if (fresh) {
          Constant *initial = initialField(g, *offset, type);
          it->second = {&g, *offset, type, initial ? initial : UndefValue::get(type), {}, {}};
        }
        it->second.loads.push_back(load);
      } else if (auto *store = dyn_cast<StoreInst>(user);
                 store && store->isSimple() &&
                 use.getOperandNo() == StoreInst::getPointerOperandIndex() &&
                 // A summarized model can also update its own globals directly.
                 !store->getFunction()->getMetadata("vereda.linked.model")) {
        Type *type = store->getValueOperand()->getType();
        if (!inside(type))
          return;
        Extent extent{*offset, type};
        for (uint64_t n = 0; n < dl.getTypeStoreSize(type); ++n)
          if (auto [it, fresh] = written.try_emplace(*offset + n, extent);
              !fresh && it->second != extent)
            it->second.second = nullptr;
        stores.push_back({*offset, store});
      } else
        return;
    }
  }
  for (auto [offset, store] : stores)
    if (auto *type = dyn_cast<IntegerType>(store->getValueOperand()->getType()))
      if (auto it = cells.find({offset, type->getBitWidth()}); it != cells.end())
        it->second.stores.push_back(store);
  for (auto &[at, cell] : cells) {
    // Any other store to one of the bytes changes part of the cell.
    bool whole = all_of(seq(cell.offset, cell.offset + at.second / 8), [&](uint64_t byte) {
      auto it = written.find(byte);
      return it == written.end() || it->second == Extent{cell.offset, cell.type};
    });
    if (whole)
      out.push_back(std::move(cell));
  }
}

bool isPrivateGlobalCandidate(const GlobalVariable &g) {
  // Model state has implicit uses that need not be operands.
  return g.hasDefinitiveInitializer() && !g.getAddressSpace() && !g.isThreadLocal() &&
         !g.getName().starts_with("__vereda_");
}

std::vector<Cell> privateCells(Module &m) {
  // Assembly may write what it names.
  SmallPtrSet<const GlobalVariable *, 8> named;
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      if (auto *call = dyn_cast<CallBase>(&i); call && call->isInlineAsm())
        named.insert_range(ir::asmMutableGlobals(*call));
  for (const auto &fragment : m.getModuleInlineAsm()) {
    SmallVector<StringRef, 8> names;
    ir::asmNames(fragment.Asm, names);
    for (StringRef name : names)
      if (auto *g = dyn_cast_or_null<GlobalVariable>(ir::asmSymbol(m, name)))
        named.insert(g);
  }
  std::vector<Cell> cells;
  for (GlobalVariable &g : m.globals())
    if (isPrivateGlobalCandidate(g) && !named.contains(&g))
      addCells(g, cells);
  return cells;
}

} // namespace vereda::analysis
