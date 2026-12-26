#include "analysis/loop_cache.h"
#include "analysis/andersen.h"
#include "ir/callee.h"
#include "ir/sanitizer.h"
#include "util/addresses.h"

#include "analysis/global_pointer_slots.h"
#include <deque>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SparseBitVector.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Operator.h>

using namespace llvm;

namespace vereda::analysis {
using Offsets = SmallVector<uint64_t, 4>;
using Target = PointsTo::Target;

namespace {
bool isHeapAllocName(StringRef name) {
  return ir::returnsFreshBlock(name) || name == "strdup" || name == "strndup";
}

bool isKnownNoPointerStore(const CallBase &call, StringRef name) {
  if (isa<DbgInfoIntrinsic, LifetimeIntrinsic, AssumeInst>(&call))
    return true;
  if (ir::isPthreadSyncNoPointerStore(name) || ir::endsProcess(name) ||
      ir::reportsError(name, call.arg_size()))
    return true;
  if (ir::atomicMarker(ir::syncOp(name)) ||
      is_contained<StringRef>({"free", "__VERIFIER_assert", "__VERIFIER_assume", "sleep", "usleep",
                               "sched_yield"},
                              name))
    return true;
  if (name.starts_with("__vereda_check_") || ir::isSanitizerReport(name) || ir::isPointerQuery(name))
    return true;
  if (name.starts_with("__VERIFIER_nondet_") && !call.getType()->isPointerTy())
    return true;
  if (ir::outputWithoutCountStore(call, name))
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
  IndexValues indices{64}; // a node keeps at most 64 precise facts
  uint64_t ptrSize;
  std::deque<Node> nodes;
  DenseMap<const Value *, unsigned> objectIds;
  DenseMap<const Value *, unsigned> values;
  DenseMap<const Value *, unsigned> cells;
  DenseMap<Target, unsigned> fields;
  DenseMap<const Value *, SmallVector<std::pair<uint64_t, unsigned>, 4>> objectFields;
  using ByteRanges = DenseMap<const Value *, SmallVector<std::pair<uint64_t, uint64_t>, 4>>;
  ByteRanges unknownRanges, escapedRanges;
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
  unsigned escapedCell = 0, threadResults = 0;
  bool hasIntToPtr = false;
  bool exhausted = false;
  bool uninitialisedUnknown;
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

  bool overlapsField(Target at, const ByteRanges &ranges) const {
    auto it = ranges.find(at.first);
    if (it == ranges.end())
      return false;
    for (auto [b, e] : it->second)
      if (!ptrSize || at.second + ptrSize < at.second ||
          rangesOverlap(at.second, at.second + ptrSize, b, e))
        return true;
    return false;
  }

  unsigned field(Target at) {
    auto [it, fresh] = fields.try_emplace(at);
    if (fresh) {
      unsigned id = make();
      it->second = id;
      objectFields[at.first].emplace_back(at.second, id);
      if (collapsed.contains(at.first))
        copy(cell(at.first), id);
      if (overlapsField(at, unknownRanges))
        markUnknown(id);
      if (overlapsField(at, escapedRanges))
        escapeNode(id);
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
    // Charge each new (node, object) pair to the graph budget. A wide
    // points-to set can be cheap when few consumers need its members.
    if (exhausted || !nodes[id].members.test_and_set(index) || limit())
      return;
    nodes[id].objects.push_back(obj);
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

  enum class ByteEffect { Unknown, Escape };

  void applyByteRange(const Value *obj, uint64_t off, uint64_t sz, ByteEffect effect) {
    if (!obj || limit())
      return;
    bool escape = effect == ByteEffect::Escape;
    // An unknown write invalidates the summary even for a precise range.
    // An escape exposes the summary only when the range is imprecise.
    if (!ptrSize || !sz || off + sz < off || collapsed.contains(obj)) {
      if (escape)
        escapeNode(cell(obj));
      else {
        collapseObject(obj);
        markUnknown(cell(obj));
      }
      return;
    }
    if (!escape)
      markUnknown(cell(obj));
    uint64_t end = off + sz;
    auto &ranges = (escape ? escapedRanges : unknownRanges)[obj];
    // Count disjoint runs, not individual byte accesses. Joining touching
    // half-open intervals introduces no new bytes. Existing fields need
    // only the current access below, while later fields see the union.
    auto first = llvm::lower_bound(ranges, off, [](auto r, uint64_t pos) {
      return r.second < pos;
    });
    if (first == ranges.end() || end < first->first) {
      if (ranges.size() >= 64) {
        if (escape)
          escapeNode(cell(obj));
        else
          collapseObject(obj);
        return;
      }
      ranges.insert(first, {off, end});
    } else {
      first->first = std::min(first->first, off);
      first->second = std::max(first->second, end);
      auto next = first + 1;
      while (next != ranges.end() && next->first <= first->second) {
        first->second = std::max(first->second, next->second);
        ++next;
      }
      ranges.erase(first + 1, next);
    }
    if (auto it = objectFields.find(obj); it != objectFields.end()) {
      auto fields = it->second;
      for (auto [fOff, fId] : fields) {
        if (fOff + ptrSize >= fOff && !rangesOverlap(fOff, fOff + ptrSize, off, end))
          continue;
        if (escape)
          escapeNode(fId);
        else
          markUnknown(fId);
      }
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
      // Its caller may be outside code, or a call through an unknown pointer.
      if (callback->getReturnType()->isPointerTy())
        escapeNode(result(callback));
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
      const Value *actual = ir::calledArgument(call, arg);
      // A pointer taken as a number, or as a pointer of another type,
      // leaves the graph.
      if (!actual && arg.getArgNo() < call.arg_size() &&
          call.getArgOperand(arg.getArgNo())->getType()->isPointerTy())
        escapeNode(value(call.getArgOperand(arg.getArgNo())));
      if (!arg.getType()->isPointerTy())
        continue;
      if (actual)
        copy(value(actual), value(&arg));
      else
        markUnknown(value(&arg));
    }
    if (call.getType()->isPointerTy()) {
      if (callee->getReturnType()->isPointerTy())
        copy(result(callee), value(&call));
      else
        markUnknown(value(&call));
    } else if (!call.getType()->isVoidTy() && callee->getReturnType()->isPointerTy()) {
      escapeNode(result(callee)); // as the argument above
    }
  }

  // A pthread_join that asks for the result reads it as an unknown pointer,
  // which may only point to what has escaped.
  void startThread(const Function *worker, unsigned argNode) {
    if (worker->isDeclaration()) {
      escapeNode(argNode);
      return;
    }
    functions.insert(worker);
    if (worker->arg_size() >= 1 && worker->getArg(0)->getType()->isPointerTy())
      copy(argNode, value(worker->getArg(0)));
    else
      escapeNode(argNode);
    if (worker->getReturnType()->isPointerTy())
      copy(result(worker), threadResults);
  }

  void handleOpaqueCall(const CallBase &call) {
    const Function *callee = ir::calledFunction(call);
    if (!uninitialisedUnknown && callee &&
        callee->getName().starts_with("__VERIFIER_nondet_uninitialised."))
      return;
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
    // Both forms take destination, byte and length in that order. A
    // short library declaration may omit the length, leaving it unknown.
    if ((name == "memset" && call.arg_size() >= 2) || isa<MemSetInst>(call)) {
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
    auto sync = ir::syncOp(name);
    if (sync == ir::SyncOp::Create && call.arg_size() >= 4) {
      const Value *start = call.getArgOperand(2);
      const Value *arg = call.getArgOperand(3);
      unsigned argNode = arg->getType()->isPointerTy() ? value(arg) : make();
      if (!arg->getType()->isPointerTy())
        markUnknown(argNode);
      if (auto *worker = dyn_cast<Function>(start->stripPointerCasts())) {
        startThread(worker, argNode);
      } else {
        unsigned startNode = value(start);
        nodes[startNode].threadStarts.emplace_back(&call, argNode);
        if (nodes[startNode].unknown)
          escapeNode(argNode);
        SmallVector<const Value *, 4> known(nodes[startNode].objects.begin(),
                                            nodes[startNode].objects.end());
        for (const Value *obj : known)
          if (auto *worker = dyn_cast<Function>(obj))
            startThread(worker, argNode);
      }
      return;
    }
    if (sync == ir::SyncOp::Join && call.arg_size() >= 2) {
      const Value *retSlot = call.getArgOperand(1);
      if (!isa<ConstantPointerNull>(retSlot))
        escapeNode(threadResults);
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
    if (sync == ir::SyncOp::Exit) {
      // Its argument is the thread's result, as in startThread.
      for (const Value *arg : call.args())
        if (arg->getType()->isPointerTy())
          copy(value(arg), threadResults);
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
        if (!owner)
          escapeNode(src); // inside an operand that is no pointer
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
              applyByteRange(owner, *off, fixedStoreSize(ty), ByteEffect::Unknown);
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
          applyByteRange(owner, *off, fixedStoreSize(ty), ByteEffect::Unknown);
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

  // Whether no object holds or ends at constant c: below the first heap
  // object, or in the last page. Any other constant may be where an object
  // the program exposed happens to lie. Other address spaces have other
  // origins: thread-locals lie just below one.
  bool holdsNoObject(const ConstantInt &c, const Type *pointer) const {
    if (pointer->getPointerAddressSpace())
      return false;
    APInt a = c.getValue().zextOrTrunc(ptrBits);
    return a.ult(HeapAlign) || (-a).ult(PageSize);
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
      auto ds = pointerOffsets(*gep, dl, indices);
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
        // Where no object lies there is still memory outside the program, so
        // the pointer is unknown, but it reaches nothing the program stored.
        auto *integer = dyn_cast<ConstantInt>(op->getOperand(0));
        hasIntToPtr |= !integer || !holdsNoObject(*integer, op->getType());
        markUnknown(dst);
        if (auto *c = dyn_cast<Constant>(op->getOperand(0)))
          scanConstant(c, nullptr);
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
    // A constant of a kind not followed (an alias, an ifunc, ...) may name
    // what its operands do.
    if (auto *c = dyn_cast<Constant>(v))
      for (const Value *op : c->operands()) {
        if (op->getType()->isPointerTy())
          escapeNode(value(op));
        else
          scanConstant(cast<Constant>(op), nullptr);
      }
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

  // Effects are monotone. A newly discovered target replays the saved
  // sizes, and a lost offset propagates through the summary cell.
  static bool recordSize(SmallVectorImpl<uint64_t> &sizes, uint64_t size) {
    if (!sizes.empty() && sizes.back() == size)
      return false;
    sizes.push_back(size);
    return true;
  }

  // A byte write can overlap any pointer field within [off, off + size).
  // When the offset or size is unknown, collapse the whole target object.
  void invalidateBytes(unsigned ptr, uint64_t size = 0) {
    if (!recordSize(nodes[ptr].byteStores, size))
      return;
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
        applyByteRange(t.first, t.second, size, ByteEffect::Unknown);
  }

  // Zero-filling an aligned range of whole pointer slots writes only null.
  // Any unaligned or symbolic offset falls back to byte invalidation.
  void invalidateZeroBytes(unsigned ptr, uint64_t size) {
    if (!recordSize(nodes[ptr].zeroByteStores, size))
      return;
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
        applyByteRange(t.first, t.second, size, ByteEffect::Unknown);
  }

  void readBytes(const Value *address, uint64_t size = 0) {
    unsigned ptr = value(address);
    if (!recordSize(nodes[ptr].byteLoads, size))
      return;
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
        applyByteRange(t.first, t.second, size, ByteEffect::Escape);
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
        else if (auto *c = dyn_cast<Constant>(op))
          scanConstant(c, nullptr); // a ptrtoint in it exposes an address
      if (auto *p2i = dyn_cast<PtrToIntInst>(&inst)) {
        escapeNode(value(p2i->getPointerOperand()));
      } else if (auto *i2p = dyn_cast<IntToPtrInst>(&inst)) {
        value(i2p); // scanExpression reads the integer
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
        if (cx->getNewValOperand()->getType()->isPointerTy()) {
          // The old value comes back inside a struct, where nothing follows it.
          readBytes(cx->getPointerOperand());
          wireStore(value(cx->getPointerOperand()), value(cx->getNewValOperand()));
        } else {
          uint64_t sz = fixedStoreSize(cx->getNewValOperand()->getType());
          readBytes(cx->getPointerOperand(), sz);
          invalidateBytes(value(cx->getPointerOperand()), sz);
        }
      } else if (auto *ret = dyn_cast<ReturnInst>(&inst)) {
        if (f->getReturnType()->isPointerTy())
          copy(value(ret->getReturnValue()), result(f));
      } else if (auto *call = dyn_cast<CallBase>(&inst)) {
        // No callee is known to leave an operand bundle's pointers alone.
        if (!isa<AssumeInst>(call))
          for (const Use &use : call->operands())
            if (call->isBundleOperand(&use) && use->getType()->isPointerTy())
              escapeNode(value(use));
        if (call->isInlineAsm()) {
          for (auto *global : ir::asmMutableGlobals(*call))
            escapeNode(value(global));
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
          SmallVector<const Value *, 4> known(nodes[calleeNode].objects.begin(),
                                              nodes[calleeNode].objects.end());
          for (const Value *obj : known)
            if (auto *fn = dyn_cast<Function>(obj))
              wireDirectCall(*call, fn);
        }
      } else if (!isa<ICmpInst>(inst) &&
                 !(inst.getType()->isPointerTy() &&
                   isa<GetElementPtrInst, BitCastInst, AddrSpaceCastInst, FreezeInst, PHINode,
                       SelectInst>(inst))) {
        // Nothing follows a pointer put in an aggregate or a vector, or
        // through any other instruction: what reads it back is unknown.
        for (const Value *op : inst.operands())
          if (op->getType()->isPointerTy())
            escapeNode(value(op));
      }
    }
  }

  // Both an unknown pointer and a lost offset force accesses through
  // the known objects' summary cells. Only stores collapse their fields.
  void propagateUnknownAccesses(const Node &n) {
    bool stores = !n.stores.empty() || !n.byteStores.empty() || !n.zeroByteStores.empty();
    if (!stores && n.loads.empty() && n.byteLoads.empty())
      return;
    SmallVector<const Value *, 4> objects(n.objects.begin(), n.objects.end());
    for (const Value *obj : objects) {
      if (stores)
        collapseObject(obj);
      unsigned c = cell(obj);
      for (unsigned dst : n.loads)
        copy(c, dst);
      if (!n.byteLoads.empty())
        escapeNode(c);
    }
  }

  Graph(const Function &entry, bool uninitialisedUnknown)
      : dl(entry.getParent()->getDataLayout()),
        ptrBits(dl.getPointerSizeInBits()),
        ptrSize(dl.getPointerSize()),
        uninitialisedUnknown(uninitialisedUnknown) {
    escapedCell = make();
    markUnknown(escapedCell);
    threadResults = make();
    // Assembly can access a pointer slot without any IR use of its address.
    ir::forModuleAsmSymbol(*entry.getParent(), [&](GlobalValue *symbol) {
      if (auto *g = dyn_cast<GlobalVariable>(symbol); g && !g->isConstant())
        escapeNode(value(g));
    });
    // A pthread_join that is not called by name may ask for any result.
    if (const Function *join = entry.getParent()->getFunction("pthread_join"))
      if (any_of(join->uses(), [](const Use &use) {
            auto *call = dyn_cast<CallBase>(use.getUser());
            return !call || !call->isCallee(&use);
          }))
        escapeNode(threadResults);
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
        // Escaping an object that points to itself adds to this list.
        SmallVector<const Value *, 4> objects(nodes[id].objects.begin(),
                                              nodes[id].objects.end());
        for (const Value *obj : objects)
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
        propagateUnknownAccesses(n);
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
        propagateUnknownAccesses(n);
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
            applyByteRange(t.first, t.second, sz, ByteEffect::Unknown);
        }
        if (!ptrSize || (t.second % ptrSize) != 0)
          for (uint64_t sz : n.zeroByteStores)
            applyByteRange(t.first, t.second, sz, ByteEffect::Unknown);
        for (uint64_t sz : n.byteLoads) {
          if (sz == 0)
            escapeNode(cell(t.first));
          else
            applyByteRange(t.first, t.second, sz, ByteEffect::Escape);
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
          for (auto [call, argNode] : n.threadStarts)
            startThread(fn, argNode);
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
        // Stop the Cartesian product as soon as the graph is unusable.
        for (size_t i = cur.seenSrc; i < srcSize; ++i)
          for (size_t j = 0; j < dstSize; ++j) {
            propagatePair(nodes[src].objects[i], nodes[dst].objects[j]);
            if (exhausted)
              return;
          }
        for (size_t i = 0; i < cur.seenSrc; ++i)
          for (size_t j = cur.seenDst; j < dstSize; ++j) {
            propagatePair(nodes[src].objects[i], nodes[dst].objects[j]);
            if (exhausted)
              return;
          }
        cur.seenSrc = srcSize;
        cur.seenDst = dstSize;
      }
      if (!progress)
        break;
    }
  }
};

PointsTo::PointsTo(const Function &entry, bool uninitialisedUnknown)
    : graph(std::make_unique<Graph>(entry, uninitialisedUnknown)) {}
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

std::optional<ArrayRef<PointsTo::Target>> PointsTo::exactTargets(const Value *pointer) const {
  if (!valid() || !pointer)
    return std::nullopt;
  auto it = graph->values.find(pointer);
  if (it == graph->values.end())
    return std::nullopt;
  const auto &n = graph->nodes[it->second];
  if (n.unknown || n.unknownOffset || n.factsOverflow)
    return std::nullopt;
  return n.facts.getArrayRef();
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

Andersen::Andersen(const Function &entry, ModuleAnalyses *shared)
    : entry(entry), shared(shared) {}
Andersen::~Andersen() = default;

ArrayRef<Target> Andersen::hints(const Value *pointer) {
  if (shared)
    return shared->pointsTo(entry).hints(pointer);
  if (!pt)
    pt = std::make_unique<PointsTo>(entry);
  return pt->hints(pointer);
}

} // namespace vereda::analysis
