#include "analysis/global_pointer_slots.h"
#include "ir/callee.h"

#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/ConstantRange.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Operator.h>

using namespace llvm;

namespace vereda::analysis {
namespace {
using Target = std::pair<const Value *, uint64_t>;
// The induction queries can spend the traversal budget on a single
// GEP. A global ends the traversal and adds no worklist entry.
constexpr unsigned MaxWork = 256;
using Offsets = SmallVector<uint64_t, 4>;

// Collect every value an integer expression can take: evaluate it over the
// values of its operands, and over their ranges when those are too many to
// list. Leaves are unrestricted, and no control flow, nowrap flag or poison
// is relied on. Each value is visited once. A cycle meets the full range at
// the value it started from.
class IndexValues {
  struct Possible {
    ConstantRange range;
    SmallSetVector<APInt, 4> values; // empty: too many to list
  };
  const CallBase *site;
  const unsigned limit;
  unsigned budget = 64;
  DenseMap<const Value *, Possible> seen;

  // Whether LLVM gives the operation a value for all of these operands.
  static bool defined(const BinaryOperator &op, const ConstantRange &a, const ConstantRange &b) {
    unsigned width = b.getBitWidth();
    if (op.isShift())
      return b.getUnsignedMax().ult(width);
    if (op.isIntDivRem())
      return !b.contains(APInt::getZero(width)) &&
             !(b.contains(APInt::getAllOnes(width)) && a.contains(APInt::getSignedMinValue(width)));
    return true;
  }

  Possible evaluate(const Value *v) {
    unsigned width = v->getType()->getIntegerBitWidth();
    Possible out{ConstantRange::getFull(width), {}};
    if (auto *c = dyn_cast<ConstantInt>(v))
      return {c->getValue(), {}};
    if (auto *arg = dyn_cast<Argument>(v)) {
      auto *actual = site && arg->getParent() == site->getCalledFunction()
                         ? ir::calledArgument(*site, *arg) : nullptr;
      return actual ? of(actual) : out;
    }
    auto add = [&](const ConstantRange &result) {
      if (out.values.size() <= limit)
        out.values.insert(*result.getSingleElement());
    };
    if (isa<SelectInst, PHINode>(v)) {
      out.range = ConstantRange::getEmpty(width);
      bool listed = true;
      for (const Value *op : drop_begin(cast<Instruction>(v)->operands(), isa<SelectInst>(v))) {
        Possible a = of(op);
        out.range = out.range.unionWith(a.range);
        listed &= !a.values.empty();
        for (const APInt &x : a.values)
          add(x);
      }
      if (!listed)
        out.values.clear();
    } else if (isa<TruncInst, ZExtInst, SExtInst>(v)) {
      auto *cast = llvm::cast<CastInst>(v);
      Possible a = of(cast->getOperand(0));
      out.range = a.range.castOp(cast->getOpcode(), width);
      for (const APInt &x : a.values)
        add(ConstantRange(x).castOp(cast->getOpcode(), width));
    } else if (auto *op = dyn_cast<BinaryOperator>(v)) {
      Possible a = of(op->getOperand(0)), b = of(op->getOperand(1));
      if (!defined(*op, a.range, b.range))
        return out;
      out.range = a.range.binaryOp(op->getOpcode(), b.range);
      for (const APInt &x : a.values)
        for (const APInt &y : b.values)
          add(ConstantRange(x).binaryOp(op->getOpcode(), y));
    }
    if (out.values.size() > limit)
      out.values.clear();
    return out;
  }

  Possible of(const Value *v) {
    auto [it, inserted] =
        seen.try_emplace(v, Possible{ConstantRange::getFull(v->getType()->getIntegerBitWidth()), {}});
    if (!inserted || !budget)
      return it->second;
    --budget;
    Possible out = evaluate(v);
    if (out.values.empty() && !out.range.isEmptySet() && !out.range.isSizeLargerThan(limit)) {
      APInt x = out.range.getLower();
      do
        out.values.insert(x++);
      while (x != out.range.getUpper());
    }
    return seen.find(v)->second = out;
  }

public:
  IndexValues(const CallBase *site, unsigned limit) : site(site), limit(limit) {}

  // An empty result means the values could not be listed.
  ArrayRef<APInt> list(const Value *v) {
    of(v);
    return seen.find(v)->second.values.getArrayRef();
  }
};

// Mirror Encoder::gep, including sign extension of narrow indices. No
// inbounds flag, dereferenceability attribute or branch fact is assumed.
Offsets offsets(const GEPOperator &gep, const DataLayout &dl, const CallBase *site, unsigned limit) {
  unsigned bits = dl.getPointerSizeInBits();
  APInt start(bits, 0);
  SmallMapVector<Value *, APInt, 4> vars;
  if (bits > 64 || gep.getPointerAddressSpace() || gep.getType()->isVectorTy() ||
      !gep.collectOffset(dl, bits, vars, start))
    return {};
  Offsets result{start.getZExtValue()};
  for (auto &[index, scale] : vars) {
    IndexValues possible(site, limit);
    ArrayRef<APInt> values = possible.list(index);
    if (values.empty() || values.size() > limit / result.size())
      return {};
    Offsets next;
    for (uint64_t off : result)
      for (const APInt &i : values)
        next.push_back((APInt(bits, off) + i.sextOrTrunc(bits) * scale).getZExtValue());
    result = std::move(next);
  }
  return result;
}

} // namespace

Offsets pointerOffsets(const GEPOperator &gep, const DataLayout &dl, const CallBase *site) {
  // Andersen retains at most 64 precise facts at a node.
  return offsets(gep, dl, site, 64);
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
      auto deltas = offsets(*gep, dl, site, MaxWork);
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
