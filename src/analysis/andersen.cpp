#include "analysis/andersen.h"
#include "ir/callee.h"

#include "analysis/global_pointer_slots.h"
#include <deque>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Operator.h>

using namespace llvm;

namespace vereda::analysis {
using Offsets = SmallVector<uint64_t, 4>;
using Target = Andersen::Target;

// Each SSA pointer and each addressed field has a node. A store *p = q
// installs q -> field for every target of p. A load q = *p installs the
// reverse direction. New edges replay old facts, new facts visit all edges.
// Cells start empty: this graph proposes positive facts only. Unknown
// calls, byte copies and type punning can invalidate any proposal.
struct Andersen::Graph {
  struct Node {
    SmallSetVector<Target, 4> facts;
    SmallSetVector<unsigned, 4> copies;
    SmallVector<unsigned, 2> loads, stores;
    SmallVector<std::pair<unsigned, Offsets>, 2> shifts;
  };

  const DataLayout &dl;
  std::deque<Node> nodes;
  DenseMap<const Value *, unsigned> values;
  DenseMap<Target, unsigned> fields;
  SmallVector<std::pair<unsigned, Target>, 32> pending;
  SmallVector<const Value *, 32> expressions;
  bool exhausted = false;
  unsigned changes = 0;

  // Bound total graph growth as well as each individual points-to set.
  // An exhausted run offers no candidates, even from already visited nodes.
  bool limit() {
    exhausted |= ++changes > 1000000;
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
      expressions.push_back(v);
    }
    return it->second;
  }

  unsigned field(Target at) {
    auto [it, fresh] = fields.try_emplace(at);
    if (fresh)
      it->second = make();
    return it->second;
  }

  void add(unsigned id, Target point) {
    if (!nodes[id].facts.insert(point))
      return;
    if (limit() || nodes[id].facts.size() > 64) {
      exhausted = true;
      return;
    }
    pending.emplace_back(id, point);
  }

  void copy(unsigned src, unsigned dst) {
    if (src == dst || !nodes[src].copies.insert(dst) || limit())
      return;
    for (Target t : nodes[src].facts)
      add(dst, t);
  }

  void solve() {
    while (!pending.empty() && !exhausted) {
      auto [id, t] = pending.pop_back_val();
      Node &n = nodes[id];
      for (unsigned dst : n.copies)
        add(dst, t);
      if (!t.first)
        continue;
      for (auto &[dst, deltas] : n.shifts)
        for (uint64_t delta : deltas)
          add(dst, {t.first, APInt(64, t.second + delta)
                                 .zextOrTrunc(dl.getPointerSizeInBits()).getZExtValue()});
      if (n.loads.empty() && n.stores.empty())
        continue;
      unsigned cell = field(t);
      for (unsigned dst : n.loads)
        copy(cell, dst);
      for (unsigned src : n.stores)
        copy(src, cell);
    }
  }

  void initializer(const GlobalVariable *g) {
    if (!g->hasInitializer())
      return;
    SmallVector<std::pair<const Constant *, uint64_t>, 8> todo{{g->getInitializer(), 0}};
    while (!todo.empty() && !exhausted) {
      auto [c, off] = todo.pop_back_val();
      Type *ty = c->getType();
      if (ty->isPointerTy()) {
        copy(value(c), field({g, off}));
      } else if (isa<ConstantArray, ConstantStruct>(c) && ty->isSized() &&
                 !dl.getTypeAllocSize(ty).isScalable()) {
        auto *st = dyn_cast<StructType>(ty);
        for (unsigned i = 0; i < c->getNumOperands(); ++i) {
          if (limit())
            return;
          auto *child = cast<Constant>(c->getOperand(i));
          uint64_t at = st ? dl.getStructLayout(st)->getElementOffset(i).getFixedValue()
                           : i * dl.getTypeAllocSize(child->getType()).getFixedValue();
          todo.emplace_back(child, off + at);
        }
      }
    }
  }

  void expression(const Value *v) {
    unsigned dst = value(v);
    if (isa<GlobalValue, AllocaInst>(v)) {
      add(dst, {v, 0});
      if (auto *g = dyn_cast<GlobalVariable>(v))
        initializer(g);
    } else if (isa<ConstantPointerNull>(v)) {
      add(dst, {nullptr, 0});
    } else if (auto *g = dyn_cast<GEPOperator>(v)) {
      auto ds = pointerOffsets(*g, dl);
      if (!ds.empty())
        nodes[value(g->getPointerOperand())].shifts.emplace_back(dst, std::move(ds));
    } else if (auto *phi = dyn_cast<PHINode>(v)) {
      for (const Value *incoming : phi->incoming_values())
        copy(value(incoming), dst);
    } else if (auto *s = dyn_cast<SelectInst>(v)) {
      copy(value(s->getTrueValue()), dst);
      copy(value(s->getFalseValue()), dst);
    } else if (auto *l = dyn_cast<LoadInst>(v)) {
      nodes[value(l->getPointerOperand())].loads.push_back(dst);
    }
  }

  explicit Graph(const Function &entry) : dl(entry.getParent()->getDataLayout()) {
    SmallSetVector<const Function *, 8> functions;
    functions.insert(&entry);
    DenseMap<const Function *, unsigned> returns;
    auto result = [&](const Function *f) {
      auto [it, fresh] = returns.try_emplace(f);
      if (fresh)
        it->second = make();
      return it->second;
    };
    for (unsigned i = 0; i < functions.size(); ++i) {
      const Function *f = functions[i];
      for (const Instruction &inst : instructions(f)) {
        if (limit())
          return;
        if (inst.getType()->isPointerTy())
          value(&inst);
        if (auto *s = dyn_cast<StoreInst>(&inst)) {
          if (s->getValueOperand()->getType()->isPointerTy())
            nodes[value(s->getPointerOperand())].stores.push_back(value(s->getValueOperand()));
        } else if (auto *ret = dyn_cast<ReturnInst>(&inst)) {
          if (f->getReturnType()->isPointerTy())
            copy(value(ret->getReturnValue()), result(f));
        } else if (auto *call = dyn_cast<CallBase>(&inst)) {
          auto *callee = ir::calledFunction(*call);
          if (!callee)
            continue;
          if (callee->isDeclaration()) {
            if (inst.getType()->isPointerTy() &&
                (callee->getName() == "malloc" || callee->getName() == "calloc")) {
              add(value(call), {call, 0});
              add(value(call), {nullptr, 0});
            }
            continue;
          }
          functions.insert(callee);
          for (const Argument &arg : callee->args())
            if (arg.getType()->isPointerTy())
              if (auto *actual = ir::calledArgument(*call, arg))
                copy(value(actual), value(&arg));
          if (inst.getType()->isPointerTy() && callee->getReturnType() == inst.getType())
            copy(result(callee), value(call));
        }
      }
    }
    while (!expressions.empty() && !exhausted)
      expression(expressions.pop_back_val());
    solve();
  }
};

Andersen::Andersen(const Function &entry) : entry(entry) {}
Andersen::~Andersen() = default;

ArrayRef<Target> Andersen::hints(const Value *pointer) {
  if (!graph)
    graph = std::make_unique<Graph>(entry);
  auto it = graph->values.find(pointer);
  if (graph->exhausted || it == graph->values.end())
    return {};
  return graph->nodes[it->second].facts.getArrayRef();
}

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

struct PointsTo::Graph {
  struct Node {
    SmallSetVector<const Value *, 4> objects;
    SmallSetVector<unsigned, 4> copies;
    SmallVector<unsigned, 2> loads, stores;
    SmallVector<const CallBase *, 2> indirectCalls;
    SmallVector<std::pair<const CallBase *, unsigned>, 2> threadStarts;
    bool unknown = false;
    bool escaped = false;
  };

  std::deque<Node> nodes;
  DenseMap<const Value *, unsigned> values;
  DenseMap<const Value *, unsigned> cells;
  SmallSetVector<const Function *, 16> functions;
  DenseMap<const Function *, unsigned> returns;
  SmallSetVector<const Value *, 16> escapedObjects;
  SmallVector<std::pair<unsigned, unsigned>, 8> memCopies;
  SmallVector<const CallBase *, 8> opaqueCalls;
  SmallVector<const Value *, 32> pendingExprs;
  SmallVector<std::pair<unsigned, const Value *>, 32> pendingObjs;
  SmallVector<unsigned, 16> pendingUnknown;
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

  unsigned result(const Function *f) {
    auto [it, fresh] = returns.try_emplace(f);
    if (fresh)
      it->second = make();
    return it->second;
  }

  void addObj(unsigned id, const Value *obj) {
    if (!obj || !nodes[id].objects.insert(obj))
      return;
    if (limit() || nodes[id].objects.size() > 512) {
      exhausted = true;
      return;
    }
    pendingObjs.emplace_back(id, obj);
  }

  void markUnknown(unsigned id) {
    if (nodes[id].unknown || limit())
      return;
    nodes[id].unknown = true;
    pendingUnknown.push_back(id);
  }

  void escapeNode(unsigned id) {
    if (nodes[id].escaped || limit())
      return;
    nodes[id].escaped = true;
    pendingEscape.push_back(id);
  }

  void escapeObject(const Value *obj) {
    if (!obj || !escapedObjects.insert(obj) || limit())
      return;
    addObj(escapedCell, obj);
    unsigned c = cell(obj);
    copy(c, escapedCell);
    copy(escapedCell, c);
    markUnknown(c);
  }

  void copy(unsigned src, unsigned dst) {
    if (src == dst || !nodes[src].copies.insert(dst) || limit())
      return;
    for (const Value *obj : nodes[src].objects)
      addObj(dst, obj);
    if (nodes[src].unknown)
      markUnknown(dst);
  }

  void wireDirectCall(const CallBase &call, const Function *callee) {
    if (ir::hasLibrarySemantics(*callee)) {
      if (callee->isDeclaration() || isHeapAllocName(callee->getName()) ||
          callee->getName() == "realloc" || callee->getName() == "pthread_create" ||
          callee->getName() == "pthread_join" ||
          isKnownNoPointerStore(call, callee->getName())) {
        handleDeclaration(call, callee);
        return;
      }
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
    if (!call.onlyReadsMemory()) {
      for (const Value *arg : call.args())
        if (arg->getType()->isPointerTy())
          escapeNode(value(arg));
    }
  }

  void handleDeclaration(const CallBase &call, const Function *callee) {
    StringRef name = callee->getName();
    if (auto *mc = dyn_cast<MemTransferInst>(&call)) {
      unsigned dst = value(mc->getRawDest());
      unsigned src = value(mc->getRawSource());
      memCopies.emplace_back(dst, src);
      return;
    }
    if (auto *ms = dyn_cast<MemSetInst>(&call)) {
      auto *c = dyn_cast<ConstantInt>(ms->getValue());
      if (!c || !c->isZero()) {
        // Non-zero memset can overwrite pointer bytes with arbitrary values.
        unsigned dst = value(ms->getRawDest());
        escapeNode(dst);
      }
      return;
    }
    if (isHeapAllocName(name) && call.getType()->isPointerTy()) {
      addObj(value(&call), &call);
      return;
    }
    if (name == "realloc" && call.getType()->isPointerTy() && call.arg_size() >= 1) {
      unsigned dst = value(&call);
      addObj(dst, &call);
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
    SmallVector<const Constant *, 8> todo{c};
    while (!todo.empty() && !exhausted) {
      const Constant *cur = todo.pop_back_val();
      if (limit())
        return;
      if (cur->getType()->isPointerTy()) {
        if (owner)
          copy(value(cur), cell(owner));
        else
          value(cur);
        continue;
      }
      if (auto *ce = dyn_cast<ConstantExpr>(cur)) {
        if (ce->getOpcode() == Instruction::PtrToInt) {
          escapeNode(value(ce->getOperand(0)));
          continue;
        }
      }
      for (unsigned i = 0; i < cur->getNumOperands(); ++i)
        if (auto *child = dyn_cast<Constant>(cur->getOperand(i)))
          todo.push_back(child);
    }
  }

  void scanExpression(const Value *v) {
    unsigned dst = value(v);
    if (isa<ConstantPointerNull>(v))
      return;
    if (isa<UndefValue, PoisonValue>(v)) {
      markUnknown(dst);
      return;
    }
    if (auto *g = dyn_cast<GlobalVariable>(v)) {
      addObj(dst, g);
      if (g->hasInitializer() && !g->isExternallyInitialized()) {
        scanConstant(g->getInitializer(), g);
      } else {
        escapeObject(g);
      }
      return;
    }
    if (isa<Function, AllocaInst>(v)) {
      addObj(dst, v);
      return;
    }
    if (auto *gep = dyn_cast<GEPOperator>(v)) {
      copy(value(gep->getPointerOperand()), dst);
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
      for (const Value *obj : nodes[p].objects)
        copy(cell(obj), dst);
      return;
    }
    if (isa<Argument, CallBase>(v))
      return;
    // Any other pointer-producing instruction (e.g., extractvalue from aggregate
    // load) conservatively yields unknown.
    markUnknown(dst);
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
          unsigned src = value(val);
          nodes[ptrNode].stores.push_back(src);
          storedPtrNodes.push_back(src);
          if (hasIntToPtr)
            escapeNode(src);
          if (nodes[ptrNode].unknown)
            escapeNode(src);
          for (const Value *obj : nodes[ptrNode].objects)
            copy(src, cell(obj));
        } else if (val->getType()->isAggregateType()) {
          // Aggregate stores may contain pointer fields.
          escapeNode(ptrNode);
        }
      } else if (auto *rmw = dyn_cast<AtomicRMWInst>(&inst)) {
        if (rmw->getType()->isPointerTy()) {
          unsigned ptrNode = value(rmw->getPointerOperand());
          unsigned valNode = value(rmw->getValOperand());
          unsigned dstNode = value(rmw);
          nodes[ptrNode].loads.push_back(dstNode);
          nodes[ptrNode].stores.push_back(valNode);
          storedPtrNodes.push_back(valNode);
          if (nodes[ptrNode].unknown) {
            markUnknown(dstNode);
            escapeNode(valNode);
          }
          for (const Value *obj : nodes[ptrNode].objects) {
            copy(cell(obj), dstNode);
            copy(valNode, cell(obj));
          }
        }
      } else if (auto *cx = dyn_cast<AtomicCmpXchgInst>(&inst)) {
        if (cx->getNewValOperand()->getType()->isPointerTy()) {
          unsigned ptrNode = value(cx->getPointerOperand());
          unsigned valNode = value(cx->getNewValOperand());
          nodes[ptrNode].stores.push_back(valNode);
          storedPtrNodes.push_back(valNode);
          if (nodes[ptrNode].unknown)
            escapeNode(valNode);
          for (const Value *obj : nodes[ptrNode].objects)
            copy(valNode, cell(obj));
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

  explicit Graph(const Function &entry) {
    escapedCell = make();
    markUnknown(escapedCell);
    functions.insert(&entry);
    for (const Argument &arg : entry.args())
      if (arg.getType()->isPointerTy())
        markUnknown(value(&arg));

    unsigned scannedFunctions = 0;
    bool intToPtrEscaped = false;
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
      while (!pendingUnknown.empty() && !exhausted) {
        unsigned id = pendingUnknown.pop_back_val();
        Node &n = nodes[id];
        for (unsigned dst : n.copies)
          markUnknown(dst);
        for (unsigned dst : n.loads)
          markUnknown(dst);
        for (unsigned src : n.stores)
          escapeNode(src);
        for (const CallBase *call : n.indirectCalls)
          handleOpaqueCall(*call);
        for (auto [call, argNode] : n.threadStarts)
          escapeNode(argNode);
        progress = true;
      }
      while (!pendingObjs.empty() && !exhausted) {
        auto [id, obj] = pendingObjs.pop_back_val();
        Node &n = nodes[id];
        for (unsigned dst : n.copies)
          addObj(dst, obj);
        if (n.escaped)
          escapeObject(obj);
        if (!n.loads.empty() || !n.stores.empty()) {
          unsigned c = cell(obj);
          for (unsigned dst : n.loads)
            copy(c, dst);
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
      // Propagate memcpy / memmove / realloc cell-to-cell copies.
      for (auto [dst, src] : memCopies) {
        if (nodes[src].unknown) {
          for (const Value *dObj : nodes[dst].objects)
            markUnknown(cell(dObj));
        }
        if (nodes[dst].unknown) {
          for (const Value *sObj : nodes[src].objects)
            escapeObject(sObj);
        }
        for (const Value *sObj : nodes[src].objects)
          for (const Value *dObj : nodes[dst].objects) {
            unsigned sc = cell(sObj), dc = cell(dObj);
            if (sc != dc && !nodes[sc].copies.contains(dc)) {
              copy(sc, dc);
              progress = true;
            }
          }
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
  return {n.objects.getArrayRef(), !n.unknown};
}

PointsTo::Result PointsTo::stored(const Value *object) const {
  if (!valid() || !object)
    return {{}, false};
  auto it = graph->cells.find(object);
  if (it == graph->cells.end())
    return {{}, !graph->escapedObjects.contains(object)};
  const auto &n = graph->nodes[it->second];
  return {n.objects.getArrayRef(), !n.unknown};
}

bool PointsTo::escaped(const Value *object) const {
  if (!valid() || !object)
    return true;
  return graph->escapedObjects.contains(object);
}

} // namespace vereda::analysis
