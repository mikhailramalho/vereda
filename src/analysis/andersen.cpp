#include "analysis/andersen.h"
#include "ir/callee.h"

#include "analysis/global_pointer_slots.h"
#include <cctype>
#include <deque>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SparseBitVector.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Operator.h>

using namespace llvm;

namespace vereda::analysis {
using Offsets = SmallVector<uint64_t, 4>;
using Target = PointsTo::Target;

namespace {
bool isHeapAllocName(StringRef name) {
  return is_contained<StringRef>(
      {"malloc", "calloc", "aligned_alloc", "valloc", "strdup", "strndup"}, name);
}

bool isPurePrintf(const CallBase &call, StringRef name) {
  if (name == "puts" || name == "putchar")
    return true;
  if (name != "printf" || call.arg_empty())
    return false;
  StringRef fmt;
  if (!getConstantStringInfo(call.getArgOperand(0), fmt))
    return false;
  // %n writes to a pointer argument; reject any format string containing it.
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

bool isKnownNoPointerStore(const CallBase &call, StringRef name) {
  if (isa<DbgInfoIntrinsic, LifetimeIntrinsic, AssumeInst>(&call))
    return true;
  if (is_contained<StringRef>(
          {"free", "pthread_mutex_lock", "pthread_mutex_unlock",
           "pthread_mutex_trylock", "pthread_mutex_init",
           "pthread_mutex_destroy", "pthread_cond_wait",
           "pthread_cond_timedwait", "pthread_cond_signal",
           "pthread_cond_broadcast", "pthread_cond_init",
           "pthread_cond_destroy", "pthread_barrier_init",
           "pthread_barrier_wait", "pthread_barrier_destroy", "pthread_exit",
           "__VERIFIER_atomic_begin", "__VERIFIER_atomic_end",
           "__VERIFIER_assert", "__VERIFIER_assume", "abort", "__assert_fail",
           "exit", "_exit", "sleep", "usleep", "sched_yield"},
          name))
    return true;
  if (name.starts_with("__VERIFIER_nondet_") && !call.getType()->isPointerTy())
    return true;
  if (isPurePrintf(call, name))
    return true;
  return false;
}
} // namespace

// Single whole-program inclusion-based pointer graph serving both sound
// may-points-to queries (PointsTo) and field-sensitive invariant hints
// (Andersen). Each object has a sound whole-object summary cell receiving all
// stores, plus per-offset field cells when pointer offsets are constant and
// aligned. Symbolic offsets, unaligned stores, byte copies and escapes
// collapse an object so its field cells also read from its summary cell.
struct PointsTo::Graph {
  struct Node {
    // Keep discovery order for queries and memcpy cursors. Graph-local
    // object numbers let copy edges test membership a word at a time
    // without allocating a dense bitmap for each small points-to set.
    SmallVector<const Value *, 4> objects;
    SparseBitVector<> members;
    SmallSetVector<Target, 4> facts;
    SmallSetVector<unsigned, 4> copies;
    SmallSetVector<unsigned, 4> objCopies;
    SmallVector<unsigned, 2> loads, stores;
    SmallVector<uint64_t, 2> byteStores, zeroByteStores, byteLoads;
    SmallVector<std::pair<unsigned, Offsets>, 2> shifts;
    SmallVector<const CallBase *, 2> indirectCalls;
    SmallVector<std::pair<const CallBase *, unsigned>, 2> threadStarts;
    bool unknown = false;
    bool escaped = false;
    bool unknownOffset = false;
    bool factsOverflow = false;
  };

  const DataLayout &dl;
  unsigned ptrBits;
  uint64_t ptrSize;
  std::deque<Node> nodes;
  DenseMap<const Value *, unsigned> objectIds;
  DenseMap<const Value *, unsigned> values;
  DenseMap<const Value *, unsigned> cells;
  DenseMap<Target, unsigned> fields;
  DenseMap<const Value *, SmallVector<std::pair<uint64_t, unsigned>, 4>> objectFields;
  DenseMap<const Value *, SmallVector<std::pair<uint64_t, uint64_t>, 4>> unknownRanges;
  DenseMap<const Value *, SmallVector<std::pair<uint64_t, uint64_t>, 4>> escapedRanges;
  DenseSet<const Value *> collapsed;
  SmallSetVector<const Function *, 16> functions;
  DenseMap<const Function *, unsigned> returns;
  SmallSetVector<const Value *, 16> escapedObjects;
  SmallVector<std::pair<unsigned, unsigned>, 8> memCopies;
  SmallVector<const Value *, 32> pendingExprs;
  struct PendingObject {
    unsigned node, index;
    const Value *object;
  };
  SmallVector<PendingObject, 32> pendingObjs;
  SmallVector<std::pair<unsigned, Target>, 32> pendingFacts;
  SmallVector<unsigned, 16> pendingUnknown;
  SmallVector<unsigned, 16> pendingUnknownOffset;
  SmallVector<unsigned, 16> pendingEscape;
  SmallVector<unsigned, 16> storedPtrNodes;
  unsigned escapedCell = 0;
  bool hasIntToPtr = false;
  bool exhausted = false;
  unsigned changes = 0;

  bool limit() {
    exhausted |= ++changes > 2000000;
    return exhausted;
  }

  unsigned make() {
    nodes.emplace_back();
    return nodes.size() - 1;
  }

  unsigned value(const Value *v) {
    auto [it, fresh] = values.try_emplace(v);
    if (fresh) {
      it->second = make();
      pendingExprs.push_back(v);
    }
    return it->second;
  }

  unsigned cell(const Value *obj) {
    auto [it, fresh] = cells.try_emplace(obj);
    if (fresh)
      it->second = make();
    return it->second;
  }

  static bool rangesOverlap(uint64_t aBegin, uint64_t aEnd, uint64_t bBegin, uint64_t bEnd) {
    return aBegin < bEnd && bBegin < aEnd;
  }

  uint64_t fixedStoreSize(Type *ty) const {
    if (!ty || !ty->isSized())
      return 0;
    TypeSize ts = dl.getTypeStoreSize(ty);
    return ts.isScalable() ? 0 : ts.getFixedValue();
  }

  unsigned field(Target at) {
    auto [it, fresh] = fields.try_emplace(at);
    if (fresh) {
      unsigned id = make();
      it->second = id;
      objectFields[at.first].emplace_back(at.second, id);
      if (collapsed.contains(at.first))
        copy(cell(at.first), id);
      if (auto ur = unknownRanges.find(at.first); ur != unknownRanges.end()) {
        for (auto [b, e] : ur->second)
          if (!ptrSize || at.second + ptrSize < at.second ||
              rangesOverlap(at.second, at.second + ptrSize, b, e)) {
            markUnknown(id);
            break;
          }
      }
      if (auto er = escapedRanges.find(at.first); er != escapedRanges.end()) {
        for (auto [b, e] : er->second)
          if (!ptrSize || at.second + ptrSize < at.second ||
              rangesOverlap(at.second, at.second + ptrSize, b, e)) {
            escapeNode(id);
            break;
          }
      }
    }
    return it->second;
  }

  unsigned result(const Function *f) {
    auto [it, fresh] = returns.try_emplace(f);
    if (fresh)
      it->second = make();
    return it->second;
  }

  void addObj(unsigned id, const Value *obj) {
    if (obj)
      addObj(id, obj, objectIds.try_emplace(obj, objectIds.size()).first->second);
  }

  void addObj(unsigned id, const Value *obj, unsigned index) {
    if (!nodes[id].members.test_and_set(index))
      return;
    nodes[id].objects.push_back(obj);
    if (limit() || nodes[id].objects.size() > 512) {
      exhausted = true;
      return;
    }
    pendingObjs.push_back({id, index, obj});
  }

  void addFact(unsigned id, Target point) {
    if (point.first)
      addObj(id, point.first);
    addKnownFact(id, point);
  }

  // The object is already present if the fact names one. Object sets keep
  // growing even after the field-sensitive hint budget runs out.
  void addKnownFact(unsigned id, Target point) {
    if (nodes[id].factsOverflow || !nodes[id].facts.insert(point))
      return;
    if (limit())
      return;
    if (nodes[id].facts.size() > 64) {
      nodes[id].factsOverflow = true;
      markUnknownOffset(id);
      return;
    }
    pendingFacts.emplace_back(id, point);
  }

  void markUnknown(unsigned id) {
    if (nodes[id].unknown || limit())
      return;
    nodes[id].unknown = true;
    pendingUnknown.push_back(id);
  }

  void markUnknownOffset(unsigned id) {
    if (nodes[id].unknownOffset || limit())
      return;
    nodes[id].unknownOffset = true;
    pendingUnknownOffset.push_back(id);
  }

  void escapeNode(unsigned id) {
    if (nodes[id].escaped || limit())
      return;
    nodes[id].escaped = true;
    pendingEscape.push_back(id);
  }

  void markByteRangeUnknown(const Value *obj, uint64_t off, uint64_t sz) {
    if (!obj || limit())
      return;
    if (!ptrSize || sz == 0 || off + sz < off) {
      collapseObject(obj);
      markUnknown(cell(obj));
      return;
    }
    uint64_t end = off + sz;
    markUnknown(cell(obj));
    if (collapsed.contains(obj))
      return;
    auto &ranges = unknownRanges[obj];
    bool covered = false;
    for (auto [b, e] : ranges)
      if (b <= off && end <= e) {
        covered = true;
        break;
      }
    if (!covered) {
      if (ranges.size() >= 64) {
        collapseObject(obj);
        return;
      }
      ranges.emplace_back(off, end);
    }
    if (auto it = objectFields.find(obj); it != objectFields.end()) {
      SmallVector<std::pair<uint64_t, unsigned>, 4> fs = it->second;
      for (auto [fOff, fId] : fs)
        if (fOff + ptrSize < fOff || rangesOverlap(fOff, fOff + ptrSize, off, end))
          markUnknown(fId);
    }
  }

  void escapeByteRange(const Value *obj, uint64_t off, uint64_t sz) {
    if (!obj || limit())
      return;
    if (!ptrSize || sz == 0 || off + sz < off || collapsed.contains(obj)) {
      escapeNode(cell(obj));
      return;
    }
    uint64_t end = off + sz;
    auto &ranges = escapedRanges[obj];
    bool covered = false;
    for (auto [b, e] : ranges)
      if (b <= off && end <= e) {
        covered = true;
        break;
      }
    if (!covered) {
      if (ranges.size() >= 64) {
        escapeNode(cell(obj));
        return;
      }
      ranges.emplace_back(off, end);
    }
    if (auto it = objectFields.find(obj); it != objectFields.end()) {
      SmallVector<std::pair<uint64_t, unsigned>, 4> fs = it->second;
      for (auto [fOff, fId] : fs)
        if (fOff + ptrSize < fOff || rangesOverlap(fOff, fOff + ptrSize, off, end))
          escapeNode(fId);
    }
  }

  void collapseObject(const Value *obj) {
    if (!obj || !collapsed.insert(obj).second || limit())
      return;
    unsigned c = cell(obj);
    // Once offsets are merged, overlapping representations can be assembled
    // from different stores. Positive targets alone are no longer exhaustive.
    markUnknown(c);
    if (escapedRanges.contains(obj))
      escapeNode(c);
    auto it = objectFields.find(obj);
    if (it != objectFields.end()) {
      SmallVector<std::pair<uint64_t, unsigned>, 4> fs = it->second;
      for (auto [fOff, fId] : fs)
        copy(c, fId);
    }
  }

  void escapeObject(const Value *obj) {
    if (!obj || !escapedObjects.insert(obj) || limit())
      return;
    if (auto *callback = dyn_cast<Function>(obj); callback && !callback->isDeclaration()) {
      functions.insert(callback);
      for (const Argument &arg : callback->args())
        if (arg.getType()->isPointerTy())
          markUnknown(value(&arg));
    }
    collapseObject(obj);
    addObj(escapedCell, obj);
    unsigned c = cell(obj);
    copy(c, escapedCell);
    copy(escapedCell, c);
    markUnknown(c);
    // Opaque code can follow pointers stored in an argument object, including
    // callbacks in aggregates, and can expose anything reachable from them.
    escapeNode(c);
  }

  void copyObjects(unsigned src, unsigned dst) {
    const auto &from = nodes[src], &to = nodes[dst];
    if (from.objects.empty()) return;
    if (to.objects.size() >= from.objects.size() && to.members.contains(from.members))
      return;
    for (const Value *obj : from.objects)
      addObj(dst, obj);
  }

  void copyObj(unsigned src, unsigned dst) {
    if (src == dst || !nodes[src].objCopies.insert(dst) || limit())
      return;
    copyObjects(src, dst);
    if (nodes[src].unknown)
      markUnknown(dst);
  }

  void copy(unsigned src, unsigned dst) {
    if (src == dst || !nodes[src].copies.insert(dst) || limit())
      return;
    copyObjects(src, dst);
    // Equal object sets can still differ in their offsets and unknown flags.
    if (!nodes[dst].factsOverflow)
      for (Target t : nodes[src].facts)
        addKnownFact(dst, t);
    if (nodes[src].unknown)
      markUnknown(dst);
    if (nodes[src].unknownOffset)
      markUnknownOffset(dst);
  }

  void wireDirectCall(const CallBase &call, const Function *callee) {
    // Linked models have library semantics even when they have a body.
    // Unknown models may move pointer representations through arbitrary bytes.
    if (ir::hasLibrarySemantics(*callee)) {
      handleDeclaration(call, callee);
      return;
    }
    functions.insert(callee);
    if (callee->isVarArg()) {
      for (unsigned i = callee->arg_size(); i < call.arg_size(); ++i)
        if (call.getArgOperand(i)->getType()->isPointerTy())
          escapeNode(value(call.getArgOperand(i)));
    }
    for (const Argument &arg : callee->args()) {
      if (!arg.getType()->isPointerTy())
        continue;
      if (const Value *actual = ir::calledArgument(call, arg))
        copy(value(actual), value(&arg));
      else
        markUnknown(value(&arg));
    }
    if (call.getType()->isPointerTy()) {
      if (callee->getReturnType()->isPointerTy())
        copy(result(callee), value(&call));
      else
        markUnknown(value(&call));
    }
  }

  void handleOpaqueCall(const CallBase &call) {
    if (call.getType()->isPointerTy())
      markUnknown(value(&call));
    // A pointer-returning readonly/readnone call (e.g. llvm.ptrmask, strchr)
    // can return an alias of a pointer argument that the caller later stores
    // through; escape its pointer arguments too.
    if (!call.onlyReadsMemory() || call.getType()->isPointerTy()) {
      for (const Value *arg : call.args())
        if (arg->getType()->isPointerTy())
          escapeNode(value(arg));
    }
  }

  void handleDeclaration(const CallBase &call, const Function *callee) {
    StringRef name = ir::libraryName(*callee);
    if ((name == "memcpy" || name == "memmove") && call.arg_size() >= 2) {
      memCopies.emplace_back(value(call.getArgOperand(0)),
                             value(call.getArgOperand(1)));
      if (call.getType()->isPointerTy())
        copy(value(call.getArgOperand(0)), value(&call));
      return;
    }
    if (name == "memset" && call.arg_size() >= 2) {
      unsigned dst = value(call.getArgOperand(0));
      uint64_t len = 0;
      if (call.arg_size() >= 3)
        if (auto *cl = dyn_cast<ConstantInt>(call.getArgOperand(2)))
          if (cl->getBitWidth() <= 64)
            len = cl->getZExtValue();
      auto *cv = dyn_cast<ConstantInt>(call.getArgOperand(1));
      if (cv && cv->isZero() && ptrSize && len > 0 && (len % ptrSize) == 0)
        invalidateZeroBytes(dst, len);
      else
        invalidateBytes(dst, len);
      if (call.getType()->isPointerTy())
        copy(dst, value(&call));
      return;
    }
    if (auto *mc = dyn_cast<MemTransferInst>(&call)) {
      unsigned dst = value(mc->getRawDest());
      unsigned src = value(mc->getRawSource());
      memCopies.emplace_back(dst, src);
      return;
    }
    if (auto *ms = dyn_cast<MemSetInst>(&call)) {
      unsigned dst = value(ms->getRawDest());
      uint64_t len = 0;
      if (auto *cl = dyn_cast<ConstantInt>(ms->getLength()))
        if (cl->getBitWidth() <= 64)
          len = cl->getZExtValue();
      auto *cv = dyn_cast<ConstantInt>(ms->getValue());
      if (cv && cv->isZero() && ptrSize && len > 0 && (len % ptrSize) == 0)
        invalidateZeroBytes(dst, len);
      else
        invalidateBytes(dst, len);
      return;
    }
    if (isHeapAllocName(name) && call.getType()->isPointerTy()) {
      unsigned dst = value(&call);
      addFact(dst, {&call, 0});
      addFact(dst, {nullptr, 0});
      if ((name == "strdup" || name == "strndup") && !call.arg_empty())
        memCopies.emplace_back(dst, value(call.getArgOperand(0)));
      return;
    }
    if (name == "realloc" && call.getType()->isPointerTy() && call.arg_size() >= 1) {
      unsigned dst = value(&call);
      addFact(dst, {&call, 0});
      addFact(dst, {nullptr, 0});
      if (call.getArgOperand(0)->getType()->isPointerTy()) {
        unsigned src = value(call.getArgOperand(0));
        copy(src, dst);
        memCopies.emplace_back(dst, src);
      }
      return;
    }
    if (name == "pthread_create" && call.arg_size() >= 4) {
      const Value *start = call.getArgOperand(2);
      const Value *arg = call.getArgOperand(3);
      unsigned argNode = arg->getType()->isPointerTy() ? value(arg) : make();
      if (auto *worker = dyn_cast<Function>(start->stripPointerCasts())) {
        if (!worker->isDeclaration()) {
          functions.insert(worker);
          if (worker->arg_size() >= 1 && worker->getArg(0)->getType()->isPointerTy())
            copy(argNode, value(worker->getArg(0)));
        } else {
          escapeNode(argNode);
        }
      } else {
        unsigned startNode = value(start);
        nodes[startNode].threadStarts.emplace_back(&call, argNode);
        if (nodes[startNode].unknown)
          escapeNode(argNode);
      }
      return;
    }
    if (name == "pthread_join" && call.arg_size() >= 2) {
      const Value *retSlot = call.getArgOperand(1);
      if (retSlot->getType()->isPointerTy() && !isa<ConstantPointerNull>(retSlot)) {
        // Any thread return value may be written into *retSlot.
        unsigned slotNode = value(retSlot);
        unsigned unknownVal = make();
        markUnknown(unknownVal);
        nodes[slotNode].stores.push_back(unknownVal);
        markUnknownOffset(slotNode);
        if (nodes[slotNode].unknown)
          escapeNode(unknownVal);
      }
      return;
    }
    if (isKnownNoPointerStore(call, name))
      return;
    handleOpaqueCall(call);
  }

  void scanConstant(const Constant *c, const GlobalVariable *owner) {
    SmallVector<std::pair<const Constant *, std::optional<uint64_t>>, 8> todo{{c, 0}};
    while (!todo.empty() && !exhausted) {
      auto [cur, off] = todo.pop_back_val();
      if (limit())
        return;
      Type *ty = cur->getType();
      if (ty->isPointerTy()) {
        unsigned src = value(cur);
        if (owner) {
          copy(src, cell(owner));
          if (off) {
            copy(src, field({owner, *off}));
            if (ptrSize && (*off % ptrSize) != 0)
              collapseObject(owner);
          } else {
            collapseObject(owner);
          }
        }
        continue;
      }
      if (auto *ce = dyn_cast<ConstantExpr>(cur)) {
        if (ce->getOpcode() == Instruction::PtrToInt) {
          escapeNode(value(ce->getOperand(0)));
          if (owner) {
            if (off)
              markByteRangeUnknown(owner, *off, fixedStoreSize(ty));
            else {
              collapseObject(owner);
              markUnknown(cell(owner));
            }
          }
          continue;
        }
      }
      if (off && isa<ConstantArray, ConstantStruct>(cur) && ty->isSized() &&
          !dl.getTypeAllocSize(ty).isScalable()) {
        auto *st = dyn_cast<StructType>(ty);
        for (unsigned i = 0; i < cur->getNumOperands(); ++i) {
          if (limit())
            return;
          auto *child = cast<Constant>(cur->getOperand(i));
          uint64_t at = st ? dl.getStructLayout(st)->getElementOffset(i).getFixedValue()
                           : i * dl.getTypeAllocSize(child->getType()).getFixedValue();
          todo.emplace_back(child, *off + at);
        }
        continue;
      }
      if (owner && !cur->isNullValue() && cur->getNumOperands() == 0) {
        if (off)
          markByteRangeUnknown(owner, *off, fixedStoreSize(ty));
        else {
          collapseObject(owner);
          markUnknown(cell(owner));
        }
      }
      for (unsigned i = 0; i < cur->getNumOperands(); ++i)
        if (auto *child = dyn_cast<Constant>(cur->getOperand(i)))
          todo.emplace_back(child, std::nullopt);
    }
  }

  void scanExpression(const Value *v) {
    unsigned dst = value(v);
    if (isa<ConstantPointerNull>(v)) {
      addFact(dst, {nullptr, 0});
      return;
    }
    if (isa<UndefValue, PoisonValue>(v)) {
      markUnknown(dst);
      return;
    }
    if (auto *g = dyn_cast<GlobalVariable>(v)) {
      addFact(dst, {g, 0});
      if (g->hasInitializer() && !g->isExternallyInitialized()) {
        scanConstant(g->getInitializer(), g);
      } else {
        escapeObject(g);
      }
      return;
    }
    if (isa<Function, AllocaInst>(v)) {
      addFact(dst, {v, 0});
      return;
    }
    if (auto *gep = dyn_cast<GEPOperator>(v)) {
      unsigned src = value(gep->getPointerOperand());
      copyObj(src, dst);
      auto ds = pointerOffsets(*gep, dl);
      if (!ds.empty()) {
        for (Target t : nodes[src].facts)
          if (t.first)
            for (uint64_t delta : ds)
              addFact(dst, {t.first, APInt(64, t.second + delta)
                                         .zextOrTrunc(ptrBits).getZExtValue()});
        if (nodes[src].unknownOffset)
          markUnknownOffset(dst);
        nodes[src].shifts.emplace_back(dst, std::move(ds));
      } else {
        markUnknownOffset(dst);
      }
      return;
    }
    if (auto *op = dyn_cast<Operator>(v)) {
      if (op->getOpcode() == Instruction::BitCast ||
          op->getOpcode() == Instruction::AddrSpaceCast) {
        if (op->getOperand(0)->getType()->isPointerTy())
          copy(value(op->getOperand(0)), dst);
        else
          markUnknown(dst);
        return;
      }
      if (op->getOpcode() == Instruction::IntToPtr) {
        hasIntToPtr = true;
        markUnknown(dst);
        return;
      }
    }
    if (auto *freeze = dyn_cast<FreezeInst>(v)) {
      copy(value(freeze->getOperand(0)), dst);
      return;
    }
    if (auto *phi = dyn_cast<PHINode>(v)) {
      for (const Value *in : phi->incoming_values())
        copy(value(in), dst);
      return;
    }
    if (auto *sel = dyn_cast<SelectInst>(v)) {
      copy(value(sel->getTrueValue()), dst);
      copy(value(sel->getFalseValue()), dst);
      return;
    }
    if (auto *l = dyn_cast<LoadInst>(v)) {
      unsigned p = value(l->getPointerOperand());
      nodes[p].loads.push_back(dst);
      if (nodes[p].unknown)
        markUnknown(dst);
      if (nodes[p].unknownOffset || nodes[p].unknown) {
        for (const Value *obj : nodes[p].objects)
          copy(cell(obj), dst);
      } else {
        for (Target t : nodes[p].facts)
          if (t.first) {
            if (ptrSize && (t.second % ptrSize) != 0)
              collapseObject(t.first);
            copy(field(t), dst);
          }
      }
      return;
    }
    if (isa<Argument, CallBase>(v))
      return;
    // Any other pointer-producing instruction (e.g., extractvalue from aggregate
    // load) conservatively yields unknown.
    markUnknown(dst);
  }

  void wireStore(unsigned ptrNode, unsigned src) {
    nodes[ptrNode].stores.push_back(src);
    storedPtrNodes.push_back(src);
    if (hasIntToPtr || nodes[ptrNode].unknown)
      escapeNode(src);
    bool unknownOff = nodes[ptrNode].unknownOffset || nodes[ptrNode].unknown;
    for (const Value *obj : nodes[ptrNode].objects) {
      copy(src, cell(obj));
      if (unknownOff)
        collapseObject(obj);
    }
    for (Target t : nodes[ptrNode].facts) {
      if (!t.first)
        continue;
      copy(src, field(t));
      if (ptrSize && (t.second % ptrSize) != 0)
        collapseObject(t.first);
    }
  }

  // A byte write can overlap any pointer field within [off, off + size).
  // When the offset or size is unknown, collapse the whole target object.
  void invalidateBytes(unsigned ptr, uint64_t size = 0) {
    nodes[ptr].byteStores.push_back(size);
    if (size == 0 || nodes[ptr].unknown || nodes[ptr].unknownOffset) {
      SmallVector<const Value *, 4> objs(nodes[ptr].objects.begin(),
                                         nodes[ptr].objects.end());
      for (const Value *obj : objs)
        collapseObject(obj);
      return;
    }
    SmallVector<Target, 4> fs(nodes[ptr].facts.begin(), nodes[ptr].facts.end());
    for (Target t : fs)
      if (t.first)
        markByteRangeUnknown(t.first, t.second, size);
  }

  // Zero-filling an aligned range of whole pointer slots writes only null.
  // Any unaligned or symbolic offset falls back to byte invalidation.
  void invalidateZeroBytes(unsigned ptr, uint64_t size) {
    nodes[ptr].zeroByteStores.push_back(size);
    if (nodes[ptr].unknown || nodes[ptr].unknownOffset) {
      SmallVector<const Value *, 4> objs(nodes[ptr].objects.begin(),
                                         nodes[ptr].objects.end());
      for (const Value *obj : objs)
        collapseObject(obj);
      return;
    }
    SmallVector<Target, 4> fs(nodes[ptr].facts.begin(), nodes[ptr].facts.end());
    for (Target t : fs)
      if (t.first && (!ptrSize || (t.second % ptrSize) != 0))
        markByteRangeUnknown(t.first, t.second, size);
  }

  void readBytes(const Value *address, uint64_t size = 0) {
    unsigned ptr = value(address);
    nodes[ptr].byteLoads.push_back(size);
    if (size == 0 || nodes[ptr].unknown || nodes[ptr].unknownOffset) {
      SmallVector<const Value *, 4> objs(nodes[ptr].objects.begin(),
                                         nodes[ptr].objects.end());
      for (const Value *obj : objs)
        escapeNode(cell(obj));
      return;
    }
    SmallVector<Target, 4> fs(nodes[ptr].facts.begin(), nodes[ptr].facts.end());
    for (Target t : fs)
      if (t.first)
        escapeByteRange(t.first, t.second, size);
  }

  void scanFunction(const Function *f) {
    for (const Instruction &inst : instructions(f)) {
      if (limit())
        return;
      if (inst.getType()->isPointerTy())
        value(&inst);
      for (const Value *op : inst.operands())
        if (op->getType()->isPointerTy())
          value(op);
      if (auto *p2i = dyn_cast<PtrToIntInst>(&inst)) {
        escapeNode(value(p2i->getPointerOperand()));
      } else if (auto *i2p = dyn_cast<IntToPtrInst>(&inst)) {
        hasIntToPtr = true;
        markUnknown(value(i2p));
      } else if (auto *s = dyn_cast<StoreInst>(&inst)) {
        const Value *val = s->getValueOperand();
        unsigned ptrNode = value(s->getPointerOperand());
        if (val->getType()->isPointerTy()) {
          wireStore(ptrNode, value(val));
        } else {
          invalidateBytes(ptrNode, fixedStoreSize(val->getType()));
        }
      } else if (auto *load = dyn_cast<LoadInst>(&inst)) {
        if (!load->getType()->isPointerTy())
          readBytes(load->getPointerOperand(), fixedStoreSize(load->getType()));
      } else if (auto *rmw = dyn_cast<AtomicRMWInst>(&inst)) {
        if (rmw->getType()->isPointerTy()) {
          unsigned ptrNode = value(rmw->getPointerOperand());
          unsigned valNode = value(rmw->getValOperand());
          unsigned dstNode = value(rmw);
          nodes[ptrNode].loads.push_back(dstNode);
          if (nodes[ptrNode].unknown)
            markUnknown(dstNode);
          if (nodes[ptrNode].unknownOffset || nodes[ptrNode].unknown) {
            for (const Value *obj : nodes[ptrNode].objects)
              copy(cell(obj), dstNode);
          } else {
            for (Target t : nodes[ptrNode].facts)
              if (t.first)
                copy(field(t), dstNode);
          }
          wireStore(ptrNode, valNode);
        } else {
          uint64_t sz = fixedStoreSize(rmw->getType());
          readBytes(rmw->getPointerOperand(), sz);
          invalidateBytes(value(rmw->getPointerOperand()), sz);
        }
      } else if (auto *cx = dyn_cast<AtomicCmpXchgInst>(&inst)) {
        if (cx->getNewValOperand()->getType()->isPointerTy())
          wireStore(value(cx->getPointerOperand()), value(cx->getNewValOperand()));
        else {
          uint64_t sz = fixedStoreSize(cx->getNewValOperand()->getType());
          readBytes(cx->getPointerOperand(), sz);
          invalidateBytes(value(cx->getPointerOperand()), sz);
        }
      } else if (auto *ret = dyn_cast<ReturnInst>(&inst)) {
        if (f->getReturnType()->isPointerTy())
          copy(value(ret->getReturnValue()), result(f));
      } else if (auto *call = dyn_cast<CallBase>(&inst)) {
        if (call->isInlineAsm()) {
          handleOpaqueCall(*call);
          continue;
        }
        if (const Function *callee = ir::calledFunction(*call)) {
          wireDirectCall(*call, callee);
        } else {
          unsigned calleeNode = value(call->getCalledOperand());
          nodes[calleeNode].indirectCalls.push_back(call);
          if (nodes[calleeNode].unknown)
            handleOpaqueCall(*call);
          for (const Value *obj : nodes[calleeNode].objects)
            if (auto *fn = dyn_cast<Function>(obj))
              wireDirectCall(*call, fn);
        }
      }
    }
  }

  explicit Graph(const Function &entry)
      : dl(entry.getParent()->getDataLayout()),
        ptrBits(dl.getPointerSizeInBits()),
        ptrSize(dl.getPointerSize()) {
    escapedCell = make();
    markUnknown(escapedCell);
    functions.insert(&entry);
    for (const Argument &arg : entry.args())
      if (arg.getType()->isPointerTy())
        markUnknown(value(&arg));

    unsigned scannedFunctions = 0;
    bool intToPtrEscaped = false;
    struct MemCopyCursor {
      size_t seenSrc = 0, seenDst = 0;
      size_t seenDstForUnknownSrc = 0, seenSrcForUnknownDst = 0;
    };
    std::vector<MemCopyCursor> memCopyCursors;
    while (!exhausted) {
      bool progress = false;
      while (scannedFunctions < functions.size() && !exhausted) {
        scanFunction(functions[scannedFunctions++]);
        progress = true;
      }
      while (!pendingExprs.empty() && !exhausted) {
        scanExpression(pendingExprs.pop_back_val());
        progress = true;
      }
      if (hasIntToPtr && !intToPtrEscaped) {
        intToPtrEscaped = true;
        for (unsigned src : storedPtrNodes)
          escapeNode(src);
        progress = true;
      }
      while (!pendingEscape.empty() && !exhausted) {
        unsigned id = pendingEscape.pop_back_val();
        for (const Value *obj : nodes[id].objects)
          escapeObject(obj);
        progress = true;
      }
      while (!pendingUnknownOffset.empty() && !exhausted) {
        unsigned id = pendingUnknownOffset.pop_back_val();
        Node &n = nodes[id];
        for (unsigned dst : n.copies)
          markUnknownOffset(dst);
        for (auto &[dst, deltas] : n.shifts)
          markUnknownOffset(dst);
        if (!n.loads.empty() || !n.stores.empty() || !n.byteStores.empty() ||
            !n.zeroByteStores.empty() || !n.byteLoads.empty()) {
          SmallVector<const Value *, 4> objs(n.objects.begin(), n.objects.end());
          for (const Value *obj : objs) {
            if (!n.stores.empty() || !n.byteStores.empty() || !n.zeroByteStores.empty())
              collapseObject(obj);
            unsigned c = cell(obj);
            for (unsigned dst : n.loads)
              copy(c, dst);
            if (!n.byteLoads.empty())
              escapeNode(c);
          }
        }
        progress = true;
      }
      while (!pendingUnknown.empty() && !exhausted) {
        unsigned id = pendingUnknown.pop_back_val();
        Node &n = nodes[id];
        for (unsigned dst : n.copies)
          markUnknown(dst);
        for (unsigned dst : n.objCopies)
          markUnknown(dst);
        for (unsigned dst : n.loads)
          markUnknown(dst);
        for (unsigned src : n.stores)
          escapeNode(src);
        for (const CallBase *call : n.indirectCalls)
          handleOpaqueCall(*call);
        for (auto [call, argNode] : n.threadStarts)
          escapeNode(argNode);
        if (!n.loads.empty() || !n.stores.empty() || !n.byteStores.empty() ||
            !n.zeroByteStores.empty() || !n.byteLoads.empty()) {
          SmallVector<const Value *, 4> objs(n.objects.begin(), n.objects.end());
          for (const Value *obj : objs) {
            if (!n.stores.empty() || !n.byteStores.empty() || !n.zeroByteStores.empty())
              collapseObject(obj);
            unsigned c = cell(obj);
            for (unsigned dst : n.loads)
              copy(c, dst);
            if (!n.byteLoads.empty())
              escapeNode(c);
          }
        }
        progress = true;
      }
      while (!pendingFacts.empty() && !exhausted) {
        auto [id, t] = pendingFacts.pop_back_val();
        Node &n = nodes[id];
        for (unsigned dst : n.copies)
          addFact(dst, t);
        if (!t.first) {
          progress = true;
          continue;
        }
        for (auto &[dst, deltas] : n.shifts)
          for (uint64_t delta : deltas)
            addFact(dst, {t.first, APInt(64, t.second + delta)
                                       .zextOrTrunc(ptrBits).getZExtValue()});
        if (!n.loads.empty() || !n.stores.empty()) {
          unsigned f = field(t);
          for (unsigned dst : n.loads)
            copy(f, dst);
          for (unsigned src : n.stores)
            copy(src, f);
          if (ptrSize && (t.second % ptrSize) != 0)
            collapseObject(t.first);
        }
        for (uint64_t sz : n.byteStores) {
          if (sz == 0)
            collapseObject(t.first);
          else
            markByteRangeUnknown(t.first, t.second, sz);
        }
        if (!ptrSize || (t.second % ptrSize) != 0)
          for (uint64_t sz : n.zeroByteStores)
            markByteRangeUnknown(t.first, t.second, sz);
        for (uint64_t sz : n.byteLoads) {
          if (sz == 0)
            escapeNode(cell(t.first));
          else
            escapeByteRange(t.first, t.second, sz);
        }
        progress = true;
      }
      while (!pendingObjs.empty() && !exhausted) {
        auto [id, index, obj] = pendingObjs.pop_back_val();
        Node &n = nodes[id];
        for (unsigned dst : n.copies)
          addObj(dst, obj, index);
        for (unsigned dst : n.objCopies)
          addObj(dst, obj, index);
        if (n.escaped)
          escapeObject(obj);
        if (!n.loads.empty() || !n.stores.empty() || !n.byteStores.empty() ||
            !n.zeroByteStores.empty() || !n.byteLoads.empty()) {
          unsigned c = cell(obj);
          bool unknownOff = n.unknownOffset || n.unknown;
          if (unknownOff) {
            if (!n.stores.empty() || !n.byteStores.empty() || !n.zeroByteStores.empty())
              collapseObject(obj);
            for (unsigned dst : n.loads)
              copy(c, dst);
            if (!n.byteLoads.empty())
              escapeNode(c);
          } else {
            if (any_of(n.byteStores, [](uint64_t sz) { return sz == 0; }))
              collapseObject(obj);
            if (any_of(n.byteLoads, [](uint64_t sz) { return sz == 0; }))
              escapeNode(c);
          }
          for (unsigned src : n.stores)
            copy(src, c);
        }
        if (auto *fn = dyn_cast<Function>(obj)) {
          for (const CallBase *call : n.indirectCalls)
            wireDirectCall(*call, fn);
          for (auto [call, argNode] : n.threadStarts) {
            if (!fn->isDeclaration()) {
              functions.insert(fn);
              if (fn->arg_size() >= 1 && fn->getArg(0)->getType()->isPointerTy())
                copy(argNode, value(fn->getArg(0)));
            } else {
              escapeNode(argNode);
            }
          }
        }
        progress = true;
      }
      // Propagate memcpy / memmove / realloc cell-to-cell copies incrementally
      // since each node's objects SetVector is append-only.
      if (memCopyCursors.size() < memCopies.size())
        memCopyCursors.resize(memCopies.size());
      for (size_t idx = 0; idx < memCopies.size(); ++idx) {
        auto [dst, src] = memCopies[idx];
        MemCopyCursor &cur = memCopyCursors[idx];
        size_t srcSize = nodes[src].objects.size();
        size_t dstSize = nodes[dst].objects.size();
        if (nodes[src].unknown) {
          for (size_t j = cur.seenDstForUnknownSrc; j < dstSize; ++j) {
            const Value *dObj = nodes[dst].objects[j];
            collapseObject(dObj);
            if (!nodes[cell(dObj)].unknown) {
              markUnknown(cell(dObj));
              progress = true;
            }
          }
          cur.seenDstForUnknownSrc = dstSize;
        }
        if (nodes[dst].unknown) {
          for (size_t i = cur.seenSrcForUnknownDst; i < srcSize; ++i)
            escapeObject(nodes[src].objects[i]);
          cur.seenSrcForUnknownDst = srcSize;
        }
        auto propagatePair = [&](const Value *sObj, const Value *dObj) {
          collapseObject(dObj);
          unsigned sc = cell(sObj), dc = cell(dObj);
          // A partial or shifted transfer can assemble a representation
          // different from either original pointer. Retain positive facts
          // for hints, but never claim the resulting set is complete.
          if (!nodes[dc].unknown) {
            markUnknown(dc);
            progress = true;
          }
          escapeNode(sc);
          if (sc != dc && !nodes[sc].copies.contains(dc)) {
            copy(sc, dc);
            progress = true;
          }
        };
        for (size_t i = cur.seenSrc; i < srcSize; ++i)
          for (size_t j = 0; j < dstSize; ++j)
            propagatePair(nodes[src].objects[i], nodes[dst].objects[j]);
        for (size_t i = 0; i < cur.seenSrc; ++i)
          for (size_t j = cur.seenDst; j < dstSize; ++j)
            propagatePair(nodes[src].objects[i], nodes[dst].objects[j]);
        cur.seenSrc = srcSize;
        cur.seenDst = dstSize;
      }
      if (!progress)
        break;
    }
  }
};

PointsTo::PointsTo(const Function &entry) : graph(std::make_unique<Graph>(entry)) {}
PointsTo::~PointsTo() = default;

bool PointsTo::valid() const { return graph && !graph->exhausted; }

PointsTo::Result PointsTo::targets(const Value *pointer) const {
  if (!valid() || !pointer)
    return {{}, false};
  if (isa<ConstantPointerNull>(pointer))
    return {{}, true};
  auto it = graph->values.find(pointer);
  if (it == graph->values.end())
    return {{}, false};
  const auto &n = graph->nodes[it->second];
  return {n.objects, !n.unknown};
}

PointsTo::Result PointsTo::stored(const Value *object) const {
  if (!valid() || !object)
    return {{}, false};
  auto it = graph->cells.find(object);
  if (it == graph->cells.end())
    return {{}, !graph->escapedObjects.contains(object)};
  const auto &n = graph->nodes[it->second];
  return {n.objects, !n.unknown};
}

std::optional<PointsTo::Target> PointsTo::singleton(const Value *pointer) const {
  if (!valid() || !pointer)
    return std::nullopt;
  auto it = graph->values.find(pointer);
  if (it == graph->values.end())
    return std::nullopt;
  const auto &n = graph->nodes[it->second];
  if (n.unknown || n.unknownOffset || n.factsOverflow || n.facts.size() != 1 ||
      !n.facts.front().first)
    return std::nullopt;
  return n.facts.front();
}

std::optional<SmallVector<const Function *, 4>>
PointsTo::functionTargets(const Value *pointer) const {
  if (!valid() || !pointer)
    return std::nullopt;
  if (isa<ConstantPointerNull>(pointer))
    return SmallVector<const Function *, 4>{};
  auto it = graph->values.find(pointer);
  if (it == graph->values.end())
    return std::nullopt;
  const auto &n = graph->nodes[it->second];
  if (n.unknown || n.unknownOffset || n.factsOverflow)
    return std::nullopt;
  for (Target fact : n.facts) {
    if (fact.second != 0)
      return std::nullopt;
    if (fact.first && !isa<Function>(fact.first))
      return std::nullopt;
  }
  SmallVector<const Function *, 4> result;
  for (const Value *obj : n.objects) {
    auto *fn = dyn_cast<Function>(obj);
    if (!fn)
      return std::nullopt;
    result.push_back(fn);
  }
  return result;
}

bool PointsTo::escaped(const Value *object) const {
  if (!valid() || !object)
    return true;
  return graph->escapedObjects.contains(object);
}

ArrayRef<Target> PointsTo::hints(const Value *pointer) const {
  if (!valid() || !pointer)
    return {};
  auto it = graph->values.find(pointer);
  if (it == graph->values.end())
    return {};
  const auto &n = graph->nodes[it->second];
  if (n.factsOverflow)
    return {};
  return n.facts.getArrayRef();
}

Andersen::Andersen(const Function &entry) : entry(entry) {}
Andersen::~Andersen() = default;

ArrayRef<Target> Andersen::hints(const Value *pointer) {
  if (!pt)
    pt = std::make_unique<PointsTo>(entry);
  return pt->hints(pointer);
}

} // namespace vereda::analysis
