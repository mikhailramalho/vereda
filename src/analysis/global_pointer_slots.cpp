#include "analysis/global_pointer_slots.h"
#include "ir/callee.h"

#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Operator.h>
#include <llvm/Support/MathExtras.h>

using namespace llvm;

namespace vereda::analysis {
namespace {
using Target = std::pair<const Value *, uint64_t>;
// The induction queries can spend the traversal budget on a single
// GEP. A global ends the traversal and adds no worklist entry.
constexpr unsigned MaxWork = 256;
using Offsets = SmallVector<uint64_t, 4>;

// Enumerate integer bit patterns without relying on control flow, nowrap
// flags or poison. Spend a shared visit budget across both arms of selects
// so a small DAG cannot turn into an exponential search.
using Indices = SmallVector<APInt, 4>;
Indices indices(const Value *v, const CallBase *site, unsigned &budget, unsigned limit) {
  if (!budget || !v->getType()->isIntegerTy())
    return {};
  --budget;
  if (auto *arg = dyn_cast<Argument>(v);
      site && arg && arg->getParent() == site->getCalledFunction()) {
    v = ir::calledArgument(*site, *arg);
    if (!v)
      return {};
    site = nullptr;
  }

  // Only the low 64 bits can reach a GEP. For wider inputs, compute
  // bounds at the original width before projecting to those bits.
  unsigned width = v->getType()->getIntegerBitWidth();
  unsigned bits = std::min(width, 64u);
  if (auto *c = dyn_cast<ConstantInt>(v))
    return {c->getValue().zextOrTrunc(bits)};
  if (isa<ZExtInst, SExtInst>(v)) {
    auto values = indices(cast<CastInst>(v)->getOperand(0), site, budget, limit);
    for (auto &i : values)
      i = isa<ZExtInst>(v) ? i.zextOrTrunc(bits) : i.sextOrTrunc(bits);
    return values;
  }

  auto *op = dyn_cast<BinaryOperator>(v);
  auto *rhs = op ? dyn_cast<ConstantInt>(op->getOperand(1)) : nullptr;
  unsigned count = width <= Log2_32(limit) ? 1u << width : limit + 1;
  if (rhs && op->getOpcode() == Instruction::And)
    count = rhs->getValue().getLimitedValue(limit) + 1;
  if (rhs && op->getOpcode() == Instruction::URem && !rhs->isZero())
    count = rhs->getValue().getLimitedValue(limit + 1);
  if (rhs && op->getOpcode() == Instruction::LShr && rhs->getValue().ult(width)) {
    unsigned remaining = width - rhs->getZExtValue();
    if (remaining <= Log2_32(limit))
      count = 1u << remaining;
  }
  if (count <= limit) {
    Indices values;
    for (unsigned i = 0; i < count; ++i)
      values.emplace_back(bits, i);
    return values;
  }

  if (auto *s = dyn_cast<SelectInst>(v)) {
    auto values = indices(s->getTrueValue(), site, budget, limit);
    if (values.empty())
      return {};
    auto other = indices(s->getFalseValue(), site, budget, limit);
    if (other.empty())
      return {};
    for (auto &i : other)
      if (!is_contained(values, i)) {
        if (values.size() == limit)
          return {};
        values.push_back(i);
      }
    return values;
  }

  // These operations commute with taking the low bits. Wrap at each
  // instruction's own width before processing any outer extension.
  if (!op || (op->getOpcode() != Instruction::Add && op->getOpcode() != Instruction::Sub &&
              op->getOpcode() != Instruction::Mul))
    return {};
  auto *c = rhs ? rhs : dyn_cast<ConstantInt>(op->getOperand(0));
  if (!c)
    return {};
  auto values = indices(op->getOperand(rhs ? 0 : 1), site, budget, limit);
  APInt k = c->getValue().zextOrTrunc(bits);
  for (auto &i : values) {
    if (op->getOpcode() == Instruction::Add)
      i += k;
    else if (op->getOpcode() == Instruction::Sub)
      i = rhs ? i - k : k - i;
    else
      i *= k;
  }
  return values;
}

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
    unsigned budget = 64;
    auto values = indices(index, site, budget, limit);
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
