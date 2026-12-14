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
// Never return a partial set when enumeration exceeds either limit.
constexpr unsigned MaxTargets = 64;
using Offsets = SmallVector<uint64_t, 4>;

// Enumerate integer bit patterns without relying on control flow, nowrap
// flags or poison. Spend a shared visit budget across both arms of selects
// so a small DAG cannot turn into an exponential search.
using Indices = SmallVector<APInt, 4>;
Indices indices(const Value *v, const CallBase *site, unsigned &budget) {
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
    auto values = indices(cast<CastInst>(v)->getOperand(0), site, budget);
    for (auto &i : values)
      i = isa<ZExtInst>(v) ? i.zextOrTrunc(bits) : i.sextOrTrunc(bits);
    return values;
  }

  auto *op = dyn_cast<BinaryOperator>(v);
  auto *rhs = op ? dyn_cast<ConstantInt>(op->getOperand(1)) : nullptr;
  unsigned count = width <= Log2_32(MaxTargets) ? 1u << width : MaxTargets + 1;
  if (rhs && op->getOpcode() == Instruction::And)
    count = rhs->getValue().getLimitedValue(MaxTargets) + 1;
  if (rhs && op->getOpcode() == Instruction::URem && !rhs->isZero())
    count = rhs->getValue().getLimitedValue(MaxTargets + 1);
  if (rhs && op->getOpcode() == Instruction::LShr && rhs->getValue().ult(width)) {
    unsigned remaining = width - rhs->getZExtValue();
    if (remaining <= Log2_32(MaxTargets))
      count = 1u << remaining;
  }
  if (count <= MaxTargets) {
    Indices values;
    for (unsigned i = 0; i < count; ++i)
      values.emplace_back(bits, i);
    return values;
  }

  if (auto *s = dyn_cast<SelectInst>(v)) {
    auto values = indices(s->getTrueValue(), site, budget);
    if (values.empty())
      return {};
    auto other = indices(s->getFalseValue(), site, budget);
    if (other.empty())
      return {};
    for (auto &i : other)
      if (!is_contained(values, i)) {
        if (values.size() == MaxTargets)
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
  auto values = indices(op->getOperand(rhs ? 0 : 1), site, budget);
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

} // namespace

// Mirror Encoder::gep, including sign extension of narrow indices. No
// inbounds flag, dereferenceability attribute or branch fact is assumed.
Offsets pointerOffsets(const GEPOperator &gep, const DataLayout &dl, const CallBase *site) {
  unsigned bits = dl.getPointerSizeInBits();
  APInt start(bits, 0);
  SmallMapVector<Value *, APInt, 4> vars;
  if (bits > 64 || gep.getPointerAddressSpace() || gep.getType()->isVectorTy() ||
      !gep.collectOffset(dl, bits, vars, start))
    return {};
  Offsets result{start.getZExtValue()};
  for (auto &[index, scale] : vars) {
    unsigned budget = 64;
    auto values = indices(index, site, budget);
    if (values.empty() || values.size() > MaxTargets / result.size())
      return {};
    Offsets next;
    for (uint64_t off : result)
      for (const APInt &i : values)
        next.push_back((APInt(bits, off) + i.sextOrTrunc(bits) * scale).getZExtValue());
    result = std::move(next);
  }
  return result;
}

namespace {
// Induction can enter any loop header with arbitrary PHI values. In a
// reducible CFG every cycle crosses such a header, so expanding only the
// other PHIs follows ordinary incoming edges and cannot chase a recurrence.
// Check each function lazily, including callers that supply actuals.
struct Merges {
  SmallPtrSet<const Function *, 2> checked;
  SmallPtrSet<const BasicBlock *, 8> blocks;

  bool contains(const PHINode &phi) {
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
};

SmallVector<Target, 4> slotsAt(const LoadInst &load, const CallBase *site, Merges &merges) {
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
      auto deltas = pointerOffsets(*gep, dl, site);
      if (deltas.empty())
        return {};
      for (uint64_t delta : deltas)
        work.insert({gep->getPointerOperand(), APInt(64, off + delta).zextOrTrunc(bits).getZExtValue()});
    } else if (auto *s = dyn_cast<SelectInst>(v)) {
      work.insert({s->getTrueValue(), off});
      work.insert({s->getFalseValue(), off});
    } else if (auto *phi = dyn_cast<PHINode>(v)) {
      if (!merges.contains(*phi))
        return {};
      for (const Value *incoming : phi->incoming_values()) {
        work.insert({incoming, off});
        if (work.size() > MaxTargets * 4)
          return {};
      }
    } else {
      return {};
    }
  }
  return slots;
}

} // namespace

SmallVector<Target, 4> globalPointerSlots(const LoadInst &load, ArrayRef<const CallBase *> calls) {
  Merges merges;
  if (calls.empty())
    return slotsAt(load, nullptr, merges);
  SmallSetVector<Target, 8> all;
  for (auto *call : calls) {
    if (ir::calledFunction(*call) != load.getFunction())
      continue;
    if (!call->getCalledFunction() || call->getFunction() == load.getFunction())
      return {};
    auto slots = slotsAt(load, call, merges);
    if (slots.empty())
      return {};
    all.insert(slots.begin(), slots.end());
    if (all.size() > MaxTargets)
      return {};
  }
  return {all.begin(), all.end()};
}

} // namespace vereda::analysis
