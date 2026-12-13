#include "analysis/andersen.h"
#include "ir/callee.h"

#include <deque>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Operator.h>

using namespace llvm;

namespace vereda::analysis {
namespace {
using Target = Andersen::Target;
// Precision limits, never truncation. A growing recurrence or a large
// index range must not leave the caller with a partial set of slots.
constexpr unsigned MaxTargets = 64;
using Offsets = SmallVector<uint64_t, 4>;

// Mirror Encoder::gep, including sign extension of narrow indices. No
// inbounds flag, dereferenceability attribute or branch fact is assumed.
Offsets offsets(const GEPOperator &gep, const DataLayout &dl, const CallBase *site = nullptr) {
  unsigned bits = dl.getPointerSizeInBits();
  APInt start(bits, 0);
  SmallMapVector<Value *, APInt, 4> vars;
  if (bits > 64 || gep.getPointerAddressSpace() || gep.getType()->isVectorTy() ||
      !gep.collectOffset(dl, bits, vars, start))
    return {};
  Offsets result{start.getZExtValue()};
  for (auto &[index, scale] : vars) {
    const Value *v = index;
    if (!v->getType()->isIntegerTy())
      return {};
    if (auto *ext = dyn_cast<ZExtInst>(v))
      v = ext->getOperand(0);
    if (auto *arg = dyn_cast<Argument>(v);
        site && arg && arg->getParent() == site->getCalledFunction()) {
      v = ir::calledArgument(*site, *arg);
      if (!v)
        return {};
    }
    unsigned width = v->getType()->getIntegerBitWidth();
    APInt high = APInt::getAllOnes(width);
    if (auto *op = dyn_cast<BinaryOperator>(v)) {
      auto *c = dyn_cast<ConstantInt>(op->getOperand(1));
      if (c && op->getOpcode() == Instruction::And)
        high = c->getValue();
      if (c && op->getOpcode() == Instruction::URem && !c->isZero())
        high = c->getValue() - 1;
    }
    if (high.uge(MaxTargets / result.size()))
      return {};
    Offsets next;
    for (uint64_t off : result)
      for (unsigned n = 0; n <= high.getZExtValue(); ++n) {
        APInt i(index->getType()->getIntegerBitWidth(), n);
        next.push_back((APInt(bits, off) + i.sextOrTrunc(bits) * scale).getZExtValue());
      }
    result = std::move(next);
  }
  return result;
}
} // namespace

static SmallVector<Target, 4> slotsAt(const LoadInst &load, const CallBase *site) {
  if (!load.isSimple() || !load.getType()->isPointerTy() ||
      load.getType()->getPointerAddressSpace() || load.getPointerAddressSpace())
    return {};
  const auto &dl = load.getDataLayout();
  unsigned bits = dl.getPointerSizeInBits();
  if (bits != 32 && bits != 64)
    return {};
  SmallSetVector<Target, 8> work;
  work.insert({load.getPointerOperand(), 0});
  SmallVector<Target, 4> slots;
  for (unsigned i = 0; i < work.size(); ++i) {
    if (work.size() > MaxTargets * 4)
      return {};
    auto [v, off] = work[i];
    if (auto *arg = dyn_cast<Argument>(v);
        site && arg && arg->getParent() == site->getCalledFunction()) {
      auto *actual = ir::calledArgument(*site, *arg);
      if (!actual || arg->hasByValAttr() || site->paramHasAttr(arg->getArgNo(), Attribute::ByVal))
        return {};
      work.insert({actual, off});
    } else if (auto *g = dyn_cast<GlobalVariable>(v)) {
      if (g->isDeclaration() || !g->getValueType()->isSized())
        return {};
      TypeSize size = dl.getTypeAllocSize(g->getValueType());
      if (size.isScalable() || off > size.getFixedValue() ||
          dl.getPointerSize() > size.getFixedValue() - off || slots.size() == MaxTargets)
        return {};
      slots.emplace_back(g, off);
    } else if (auto *gep = dyn_cast<GEPOperator>(v)) {
      auto deltas = offsets(*gep, dl, site);
      if (deltas.empty())
        return {};
      for (uint64_t delta : deltas)
        work.insert({gep->getPointerOperand(), APInt(bits, off + delta).getZExtValue()});
    } else if (auto *s = dyn_cast<SelectInst>(v)) {
      work.insert({s->getTrueValue(), off});
      work.insert({s->getFalseValue(), off});
    } else {
      // In particular a loop-header phi is arbitrary during induction.
      return {};
    }
  }
  return slots;
}

SmallVector<Target, 4> Andersen::globalSlots(const LoadInst &load,
                                             ArrayRef<const CallBase *> calls) {
  if (calls.empty())
    return slotsAt(load, nullptr);
  SmallSetVector<Target, 8> all;
  for (auto *call : calls) {
    if (ir::calledFunction(*call) != load.getFunction())
      continue;
    if (!call->getCalledFunction() || call->getFunction() == load.getFunction())
      return {};
    auto slots = slotsAt(load, call);
    if (slots.empty())
      return {};
    all.insert(slots.begin(), slots.end());
    if (all.size() > MaxTargets)
      return {};
  }
  return {all.begin(), all.end()};
}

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
    if (limit() || nodes[id].facts.size() > MaxTargets) {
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
          add(dst, {t.first, APInt(dl.getPointerSizeInBits(), t.second + delta).getZExtValue()});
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
      auto ds = offsets(*g, dl);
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

Andersen::Andersen(const Function &entry) : graph(std::make_unique<Graph>(entry)) {}
Andersen::~Andersen() = default;

ArrayRef<Target> Andersen::hints(const Value *pointer) const {
  auto it = graph->values.find(pointer);
  if (graph->exhausted || it == graph->values.end())
    return {};
  return graph->nodes[it->second].facts.getArrayRef();
}

} // namespace vereda::analysis
