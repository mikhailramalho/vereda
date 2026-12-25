#include "analysis/global_pointer_slots.h"
#include "ir/callee.h"

#include <deque>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/SCCIterator.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/ConstantRange.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Operator.h>

using namespace llvm;

// An integer expression and the ones it reads that have no values yet.
struct vereda::analysis::IndexNode {
  const Value *v;
  SmallVector<IndexNode *, 2> inputs;
};
using vereda::analysis::IndexNode;

template <> struct llvm::GraphTraits<IndexNode *> {
  using NodeRef = IndexNode *;
  using ChildIteratorType = SmallVectorImpl<IndexNode *>::iterator;
  static NodeRef getEntryNode(NodeRef n) { return n; }
  static ChildIteratorType child_begin(NodeRef n) { return n->inputs.begin(); }
  static ChildIteratorType child_end(NodeRef n) { return n->inputs.end(); }
};

namespace vereda::analysis {
namespace {
using Target = std::pair<const Value *, uint64_t>;
// The induction queries can spend the traversal budget on a single
// GEP. A global ends the traversal and adds no worklist entry.
constexpr unsigned MaxWork = 256;
using Offsets = SmallVector<uint64_t, 4>;

// Whether LLVM gives the operation a value for all of these operands.
bool defined(const BinaryOperator &op, const ConstantRange &a, const ConstantRange &b) {
  unsigned width = b.getBitWidth();
  if (op.isShift())
    return b.getUnsignedMax().ult(width);
  if (op.isIntDivRem()) {
    bool overflows = (op.getOpcode() == Instruction::SDiv || op.getOpcode() == Instruction::SRem) &&
                     b.contains(APInt::getAllOnes(width)) &&
                     a.contains(APInt::getSignedMinValue(width));
    return !b.contains(APInt::getZero(width)) && !overflows;
  }
  return true;
}

} // namespace

SmallVector<const Value *, 2> IndexValues::inputs(const Value *v) const {
  if (auto *arg = dyn_cast<Argument>(v)) {
    if (site && arg->getParent() == site->getCalledFunction())
      if (auto *actual = ir::calledArgument(*site, *arg))
        return {actual};
  } else if (isa<SelectInst, PHINode, BinaryOperator, TruncInst, ZExtInst, SExtInst>(v)) {
    auto operands = drop_begin(cast<Instruction>(v)->operands(), isa<SelectInst>(v));
    return {operands.begin(), operands.end()};
  }
  return {};
}

IndexValues::Possible IndexValues::apply(const Value *v) const {
  unsigned width = v->getType()->getIntegerBitWidth();
  Possible out{ConstantRange::getFull(width), {}};
  if (auto *c = dyn_cast<ConstantInt>(v))
    return {c->getValue(), {}};
  auto operands = inputs(v);
  if (operands.empty())
    return out;
  auto of = [&](const Value *op) -> const Possible & { return seen.find(op)->second; };
  if (isa<Argument>(v))
    return of(operands[0]);
  auto add = [&](const ConstantRange &result) {
    if (out.values.size() <= limit)
      out.values.insert(*result.getSingleElement());
  };
  if (isa<SelectInst, PHINode>(v)) {
    out.range = ConstantRange::getEmpty(width);
    bool listed = true;
    for (const Value *op : operands) {
      const Possible &a = of(op);
      out.range = out.range.unionWith(a.range);
      listed &= !a.values.empty();
      for (const APInt &x : a.values)
        add(x);
    }
    if (!listed)
      out.values.clear();
  } else if (auto *cast = dyn_cast<CastInst>(v)) {
    const Possible &a = of(operands[0]);
    out.range = a.range.castOp(cast->getOpcode(), width);
    for (const APInt &x : a.values)
      add(ConstantRange(x).castOp(cast->getOpcode(), width));
  } else {
    auto *op = llvm::cast<BinaryOperator>(v);
    const Possible &a = of(operands[0]), &b = of(operands[1]);
    if (!defined(*op, a.range, b.range))
      return out;
    out.range = a.range.binaryOp(op->getOpcode(), b.range);
    // The remaining pairs add nothing once the whole range is listed.
    for (const APInt &x : a.values)
      for (const APInt &y : b.values) {
        if (out.values.size() > limit || !out.range.isSizeLargerThan(out.values.size()))
          break;
        add(ConstantRange(x).binaryOp(op->getOpcode(), y));
      }
  }
  if (out.values.size() > limit)
    out.values.clear();
  return out;
}

IndexValues::Possible IndexValues::enumerate(Possible out) const {
  if (out.values.empty() && !out.range.isEmptySet() && !out.range.isSizeLargerThan(limit)) {
    APInt x = out.range.getLower();
    do
      out.values.insert(x++);
    while (x != out.range.getUpper());
  }
  return out;
}

// The values of a cycle must not depend on where a query enters it. Take its
// phis as unrestricted, evaluate everything else in the order it is computed,
// then evaluate each phi once from those results. The rest of the cycle keeps
// the values it had, so nothing is evaluated again.
void IndexValues::close(ArrayRef<IndexNode *> cycle) {
  SmallPtrSet<IndexNode *, 8> pending;
  SmallVector<std::pair<IndexNode *, bool>> work;
  SmallVector<const Value *> phis;
  for (IndexNode *n : cycle)
    if (isa<PHINode>(n->v)) {
      phis.push_back(n->v);
    } else {
      pending.insert(n);
      work.emplace_back(n, false);
    }
  while (!work.empty()) {
    auto [n, ready] = work.pop_back_val();
    if (ready) {
      seen.find(n->v)->second = evaluate(n->v);
    } else if (pending.erase(n)) {
      work.emplace_back(n, true);
      for (IndexNode *input : n->inputs)
        work.emplace_back(input, false);
    }
  }
  SmallVector<Possible> results;
  for (const Value *phi : phis)
    results.push_back(evaluate(phi));
  for (auto [phi, result] : zip(phis, results))
    seen.find(phi)->second = std::move(result);
}

ArrayRef<APInt> IndexValues::list(const Value *index) {
  if (!seen.contains(index)) {
    // Neither step recurses: an expression can be as long as the function.
    std::deque<IndexNode> nodes;
    DenseMap<const Value *, IndexNode *> added;
    auto add = [&](const Value *v) {
      auto [it, isNew] = added.try_emplace(v, nullptr);
      if (isNew) {
        it->second = &nodes.emplace_back(IndexNode{v, {}});
        seen.try_emplace(
            v, enumerate({ConstantRange::getFull(v->getType()->getIntegerBitWidth()), {}}));
      }
      return it->second;
    };
    add(index);
    for (size_t i = 0; i < nodes.size(); ++i)
      for (const Value *op : inputs(nodes[i].v))
        if (added.contains(op) || !seen.contains(op))
          nodes[i].inputs.push_back(add(op));
    // Inputs come before what reads them.
    for (auto scc = scc_begin(&nodes.front()); !scc.isAtEnd(); ++scc)
      if (scc.hasCycle())
        close(*scc);
      else
        seen.find(scc->front()->v)->second = evaluate(scc->front()->v);
  }
  return seen.find(index)->second.values.getArrayRef();
}

// Mirror Encoder::gep, including sign extension of narrow indices. No
// inbounds flag, dereferenceability attribute or branch fact is assumed.
Offsets pointerOffsets(const GEPOperator &gep, const DataLayout &dl, IndexValues &indices) {
  unsigned bits = dl.getPointerSizeInBits();
  APInt start(bits, 0);
  SmallMapVector<Value *, APInt, 4> vars;
  if (bits > 64 || gep.getPointerAddressSpace() || gep.getType()->isVectorTy() ||
      !gep.collectOffset(dl, bits, vars, start))
    return {};
  Offsets result{start.getZExtValue()};
  for (auto &[index, scale] : vars) {
    ArrayRef<APInt> values = indices.list(index);
    if (values.empty() || values.size() > indices.limit / result.size())
      return {};
    Offsets next;
    for (uint64_t off : result)
      for (const APInt &i : values)
        next.push_back((APInt(bits, off) + i.sextOrTrunc(bits) * scale).getZExtValue());
    result = std::move(next);
  }
  return result;
}

IndexValues &SlotMerges::indices(const CallBase *site) {
  return values.try_emplace(site, MaxWork, site).first->second;
}

// Induction can enter any loop header with arbitrary PHI values. In a
// reducible CFG every cycle crosses such a header, so expanding only the
// other PHIs follows ordinary incoming edges and cannot chase a recurrence.
// Check each function lazily, including callers that supply actuals.
bool SlotMerges::contains(const PHINode &phi) {
  auto *f = const_cast<Function *>(phi.getFunction());
  if (checked.insert(f).second) {
    DominatorTree dt(*f);
    LoopInfo li(dt);
    ReversePostOrderTraversal<Function *> order(f);
    if (containsIrreducibleCFG<BasicBlock *>(order, li))
      return false;
    for (auto *bb : order)
      if (!bb->phis().empty() && !li.isLoopHeader(bb) &&
          all_of(predecessors(bb), [&](auto *pred) { return dt.isReachableFromEntry(pred); }))
        blocks.insert(bb);
  }
  return blocks.contains(phi.getParent());
}

namespace {

using Targets = SmallSetVector<Target, 8>;

// Distinguish unfinished expressions from terminal slots. The latter
// require no further expansion and are shared across all call sites.
bool slotsAt(const LoadInst &load, const CallBase *site, SlotMerges &merges, Targets &slots) {
  if (!load.isSimple() || !load.getType()->isPointerTy() ||
      load.getType()->getPointerAddressSpace() || load.getPointerAddressSpace())
    return false;
  const auto &dl = load.getDataLayout();
  unsigned bits = dl.getPointerSizeInBits();
  if (bits != 32 && bits != 64)
    return false;
  Targets work;
  bool reachedGlobal = false;
  auto add = [&](const Value *v, uint64_t off) {
    if (auto *g = dyn_cast<GlobalVariable>(v)) {
      if (g->isDeclaration() || !g->getValueType()->isSized())
        return false;
      TypeSize size = dl.getTypeAllocSize(g->getValueType());
      if (size.isScalable() || off > size.getFixedValue() ||
          dl.getPointerSize() > size.getFixedValue() - off)
        return false;
      reachedGlobal = true;
      slots.insert({g, off});
      return slots.size() <= MaxWork;
    }
    work.insert({v, off});
    return work.size() <= MaxWork;
  };
  if (!add(load.getPointerOperand(), 0))
    return false;
  for (unsigned i = 0; i < work.size(); ++i) {
    auto [v, off] = work[i];
    if (auto *arg = dyn_cast<Argument>(v);
        site && arg && arg->getParent() == site->getCalledFunction()) {
      auto *actual = ir::calledArgument(*site, *arg);
      if (!actual || arg->hasByValAttr() || site->paramHasAttr(arg->getArgNo(), Attribute::ByVal))
        return false;
      if (!add(actual, off))
        return false;
    } else if (auto *gep = dyn_cast<GEPOperator>(v)) {
      auto deltas = pointerOffsets(*gep, dl, merges.indices(site));
      if (deltas.empty())
        return false;
      for (uint64_t delta : deltas)
        if (!add(gep->getPointerOperand(), APInt(64, off + delta).zextOrTrunc(bits).getZExtValue()))
          return false;
    } else if (auto *s = dyn_cast<SelectInst>(v)) {
      if (!add(s->getTrueValue(), off) || !add(s->getFalseValue(), off))
        return false;
    } else if (auto *phi = dyn_cast<PHINode>(v)) {
      if (!merges.contains(*phi))
        return false;
      for (const Value *incoming : phi->incoming_values())
        if (!add(incoming, off))
          return false;
    } else {
      return false;
    }
  }
  return reachedGlobal;
}

} // namespace

SmallVector<Target, 4> globalPointerSlots(SlotMerges &merges, const LoadInst &load,
                                            ArrayRef<const CallBase *> calls) {
  Targets all;
  if (calls.empty() && !slotsAt(load, nullptr, merges, all))
    return {};
  for (auto *call : calls) {
    if (ir::calledFunction(*call) != load.getFunction())
      continue;
    if (!call->getCalledFunction() || call->getFunction() == load.getFunction() ||
        !slotsAt(load, call, merges, all))
      return {};
  }
  return {all.begin(), all.end()};
}

} // namespace vereda::analysis
