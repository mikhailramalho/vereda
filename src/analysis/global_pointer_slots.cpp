#include "analysis/global_pointer_slots.h"
#include "ir/callee.h"

#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/IR/Operator.h>

using namespace llvm;

namespace vereda::analysis {
namespace {
using Target = std::pair<const Value *, uint64_t>;
// Never return a partial set when enumeration exceeds either limit.
constexpr unsigned MaxTargets = 64;
using Offsets = SmallVector<uint64_t, 4>;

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

namespace {
SmallVector<Target, 4> slotsAt(const LoadInst &load, const CallBase *site) {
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

} // namespace

SmallVector<Target, 4> globalPointerSlots(const LoadInst &load, ArrayRef<const CallBase *> calls) {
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

} // namespace vereda::analysis
