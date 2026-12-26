#include "analysis/numerical.h"

using namespace llvm;

namespace vereda::analysis::numerical {

ConstantRange zeroRange(unsigned width) {
  return ConstantRange(APInt(width, 0));
}

ConstantRange negateRange(const ConstantRange &a) {
  return zeroRange(a.getBitWidth()).sub(a);
}

bool isDefinedBinary(Instruction::BinaryOps op, const ConstantRange &a,
                     const ConstantRange &b) {
  if (a.isEmptySet() || b.isEmptySet())
    return true;
  unsigned w = a.getBitWidth();
  switch (op) {
  case Instruction::UDiv:
  case Instruction::URem:
    return !b.contains(APInt(w, 0));
  case Instruction::SDiv:
  case Instruction::SRem:
    return !b.contains(APInt(w, 0)) &&
           !(a.contains(APInt::getSignedMinValue(w)) && b.contains(APInt::getAllOnes(w)));
  case Instruction::Shl:
  case Instruction::LShr:
  case Instruction::AShr:
    return b.getUnsignedMax().ult(w);
  default:
    return true;
  }
}

ConstantRange evalBinary(Instruction::BinaryOps op, const ConstantRange &a,
                         const ConstantRange &b) {
  unsigned w = a.getBitWidth();
  if (a.isEmptySet() || b.isEmptySet())
    return ConstantRange::getEmpty(w);
  // LLVM's ConstantRange drops poison outcomes (division/remainder by zero,
  // signed INT_MIN / -1, and shifts by >= bit width). Over-approximate those
  // cases with the full range so abstract transfer covers every value the
  // walker can produce.
  if (!isDefinedBinary(op, a, b))
    return ConstantRange::getFull(w);
  return a.binaryOp(op, b);
}

ConstantRange evalCast(Instruction::CastOps op, const ConstantRange &a,
                       unsigned destWidth) {
  return a.castOp(op, destWidth);
}

ConstantRange evalICmp(ICmpInst::Predicate pred, const ConstantRange &a,
                       const ConstantRange &b, const ConstantRange *difference) {
  if (a.icmp(pred, b))
    return ConstantRange(APInt(1, 1));
  if (a.icmp(ICmpInst::getInversePredicate(pred), b))
    return ConstantRange(APInt(1, 0));
  if (difference && ICmpInst::isEquality(pred)) {
    bool mayEqual = difference->contains(APInt(difference->getBitWidth(), 0));
    if (!mayEqual || difference->isSingleElement())
      return ConstantRange(APInt(1, mayEqual == (pred == ICmpInst::ICMP_EQ)));
  }
  return ConstantRange::getFull(1);
}

ConstantRange evalSelect(const ConstantRange &cond, const ConstantRange &t,
                         const ConstantRange &f) {
  if (const APInt *known = cond.getSingleElement())
    return known->isOne() ? t : f;
  return joinRange(t, f);
}

std::optional<ConstantRange>
evalInteger(const Instruction &i, function_ref<ConstantRange(const Value *)> get) {
  unsigned w = i.getType()->getIntegerBitWidth();
  auto integer = [](const Value *v) { return v->getType()->isIntegerTy(); };
  if (auto *bo = dyn_cast<BinaryOperator>(&i))
    return evalBinary(bo->getOpcode(), get(bo->getOperand(0)), get(bo->getOperand(1)));
  if (auto *c = dyn_cast<CastInst>(&i); c && integer(c->getOperand(0)))
    return evalCast(c->getOpcode(), get(c->getOperand(0)), w);
  if (auto *cmp = dyn_cast<ICmpInst>(&i); cmp && integer(cmp->getOperand(0)))
    return evalICmp(cmp->getPredicate(), get(cmp->getOperand(0)), get(cmp->getOperand(1)));
  if (auto *s = dyn_cast<SelectInst>(&i); s && integer(s->getCondition()))
    return evalSelect(get(s->getCondition()), get(s->getTrueValue()), get(s->getFalseValue()));
  return std::nullopt;
}

std::optional<Instruction::BinaryOps> atomicRMWBinaryOp(AtomicRMWInst::BinOp op) {
  switch (op) {
  case AtomicRMWInst::Add: return Instruction::Add;
  case AtomicRMWInst::Sub: return Instruction::Sub;
  case AtomicRMWInst::And: return Instruction::And;
  case AtomicRMWInst::Or: return Instruction::Or;
  case AtomicRMWInst::Xor: return Instruction::Xor;
  default: return std::nullopt;
  }
}

RefinedPair refineICmp(ICmpInst::Predicate pred, const ConstantRange &lhs,
                       const ConstantRange &rhs) {
  ConstantRange nextLhs = lhs.intersectWith(ConstantRange::makeAllowedICmpRegion(pred, rhs));
  ConstantRange nextRhs = rhs.intersectWith(
      ConstantRange::makeAllowedICmpRegion(ICmpInst::getSwappedPredicate(pred), lhs));
  return {nextLhs, nextRhs, !nextLhs.isEmptySet() && !nextRhs.isEmptySet()};
}

ConstantRange joinRange(const ConstantRange &a, const ConstantRange &b) {
  if (a.contains(b))
    return a;
  return a.unionWith(b);
}

ConstantRange widenToThresholds(const ConstantRange &oldRange, const ConstantRange &nowRange,
                                ArrayRef<APInt> thresholds) {
  ConstantRange joined = joinRange(oldRange, nowRange);
  if (oldRange.isEmptySet() || joined == oldRange || joined.isFullSet())
    return joined;
  auto less = [](const APInt &a, const APInt &b) { return a.ult(b); };
  APInt lo = joined.getLower(), hi = joined.getUpper() - 1, missing = lo - joined.getUpper();
  APInt down(lo.getBitWidth(), 0), up = down;
  if (lo != oldRange.getLower())
    down = lo - *std::prev(llvm::upper_bound(thresholds, lo, less));
  if (joined.getUpper() != oldRange.getUpper())
    up = *llvm::lower_bound(thresholds, hi, less) - hi;
  bool overflow = false;
  if (down.uadd_ov(up, overflow).uge(missing) || overflow)
    return ConstantRange::getFull(lo.getBitWidth());
  return ConstantRange(lo - down, hi + up + 1);
}

ConstantRange widenUnsignedExtrema(const ConstantRange &oldRange,
                                   const ConstantRange &nowRange) {
  if (oldRange.isEmptySet())
    return nowRange;
  if (oldRange.contains(nowRange))
    return oldRange;
  ConstantRange joined = oldRange.unionWith(nowRange);
  APInt lo = oldRange.getUnsignedMin(), hi = oldRange.getUnsignedMax();
  if (joined.getUnsignedMin().ult(lo))
    lo.clearAllBits();
  if (joined.getUnsignedMax().ugt(hi))
    hi.setAllBits();
  return ConstantRange::getNonEmpty(lo, hi + 1);
}

ConstantRange widenSignedThresholds(const ConstantRange &oldRange,
                                    const ConstantRange &nowRange,
                                    ArrayRef<ArrayRef<APInt>> thresholdSets) {
  if (oldRange.isEmptySet())
    return nowRange;
  if (oldRange.contains(nowRange))
    return oldRange;
  unsigned w = oldRange.getBitWidth();
  APInt lo = oldRange.getSignedMin(), hi = oldRange.getSignedMax();
  if (APInt m = nowRange.getSignedMin(); m.slt(lo)) {
    lo = APInt::getSignedMinValue(w);
    for (ArrayRef<APInt> ts : thresholdSets)
      for (const APInt &t : ts)
        if (t.sle(m) && t.sgt(lo))
          lo = t;
  }
  if (APInt m = nowRange.getSignedMax(); m.sgt(hi)) {
    hi = APInt::getSignedMaxValue(w);
    for (ArrayRef<APInt> ts : thresholdSets)
      for (const APInt &t : reverse(ts))
        if (t.sge(m) && t.slt(hi))
          hi = t;
  }
  return ConstantRange::getNonEmpty(lo, hi + 1);
}

ConstantRange joinOrWiden(const ConstantRange &oldRange,
                          const ConstantRange &nowRange,
                          WidenPolicy policy,
                          ArrayRef<ArrayRef<APInt>> thresholdSets) {
  switch (policy) {
  case WidenPolicy::JoinOnly:
    return joinRange(oldRange, nowRange);
  case WidenPolicy::UnsignedExtrema:
    return widenUnsignedExtrema(oldRange, nowRange);
  case WidenPolicy::SignedThresholds:
    return widenSignedThresholds(oldRange, nowRange, thresholdSets);
  }
  llvm_unreachable("unhandled WidenPolicy");
}

ConstantRange narrowRange(const ConstantRange &oldRange,
                          const ConstantRange &nowRange) {
  return oldRange.intersectWith(nowRange);
}

std::optional<ConstantRange> differenceFromRanges(const ConstantRange &a,
                                                  const ConstantRange &b) {
  if (a.getBitWidth() != b.getBitWidth())
    return std::nullopt;
  return a.sub(b);
}

ConstantRange projectDifference(const ConstantRange &known,
                                const ConstantRange &difference,
                                bool knownIsFirst) {
  return knownIsFirst ? known.sub(difference) : known.add(difference);
}

} // namespace vereda::analysis::numerical
