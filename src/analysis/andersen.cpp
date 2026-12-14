#include "analysis/andersen.h"
#include "ir/callee.h"

#include "analysis/global_pointer_slots.h"
#include <deque>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/IR/InstIterator.h>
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

} // namespace vereda::analysis
