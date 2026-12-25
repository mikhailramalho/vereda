#include "analysis/numerical.h"
#include <cassert>
#include <iostream>
#include <vector>

using namespace llvm;
using namespace vereda::analysis::numerical;

static ConstantRange range8(uint64_t lo, uint64_t hi) {
  return ConstantRange(APInt(8, lo), APInt(8, hi));
}

static ConstantRange single8(uint64_t v) {
  return ConstantRange(APInt(8, v));
}

int main() {
  // 0. Ends that grow stop at thresholds, around the circle too.
  {
    std::vector<APInt> at{APInt(8, 0), APInt(8, 9), APInt(8, 100), APInt(8, 200), APInt(8, 255)};
    assert(widenToThresholds(single8(0), single8(1), at) == range8(0, 10));
    assert(widenToThresholds(range8(0, 10), single8(10), at) == range8(0, 101));
    assert(widenToThresholds(range8(20, 30), single8(40), at) == range8(20, 101));
    assert(widenToThresholds(range8(20, 30), single8(15), at) == range8(9, 30));
    assert(widenToThresholds(range8(1, 0), single8(5), at) == range8(1, 0)); // all but 0
    assert(widenToThresholds(range8(250, 5), single8(6), at) == range8(250, 10));
    assert(widenToThresholds(range8(101, 100), single8(100), at).isFullSet());
    assert(widenToThresholds(ConstantRange::getEmpty(8), single8(3), at) == single8(3));
    ConstantRange r = single8(0);
    for (unsigned v = 1; v < 256; ++v) {
      ConstantRange next = widenToThresholds(r, single8(v), at);
      assert(next.contains(r) && next.contains(single8(v)));
      r = next;
    }
    assert(r.isFullSet());
  }

  // 1. Wrapped arithmetic and negation.
  {
    auto maxU8 = single8(255);
    auto one = single8(1);
    auto wrapped = evalBinary(Instruction::Add, maxU8, one);
    assert(wrapped == single8(0));

    auto r = range8(250, 4); // wrapped [250..255, 0..3]
    auto neg = negateRange(r);
    assert(neg.contains(APInt(8, 6)));   // -250 = 6 (mod 256)
    assert(neg.contains(APInt(8, 253))); // -3 = 253 (mod 256)
    assert(neg.contains(APInt(8, 0)));   // -0 = 0
    assert(!neg.contains(APInt(8, 7)));

    auto ext = evalCast(Instruction::ZExt, single8(200), 16);
    assert(ext == ConstantRange(APInt(16, 200)));
    auto sext = evalCast(Instruction::SExt, single8(255), 16);
    assert(sext == ConstantRange(APInt(16, 0xffff)));

    assert(atomicRMWBinaryOp(AtomicRMWInst::Add) == Instruction::Add);
    assert(atomicRMWBinaryOp(AtomicRMWInst::Sub) == Instruction::Sub);
    assert(atomicRMWBinaryOp(AtomicRMWInst::And) == Instruction::And);
    assert(atomicRMWBinaryOp(AtomicRMWInst::Or) == Instruction::Or);
    assert(atomicRMWBinaryOp(AtomicRMWInst::Xor) == Instruction::Xor);
    assert(!atomicRMWBinaryOp(AtomicRMWInst::Xchg).has_value());

    // Poison-capable operations over-approximate to full instead of dropping outcomes.
    assert(evalBinary(Instruction::UDiv, range8(1, 10), range8(0, 3)).isFullSet());
    assert(evalBinary(Instruction::URem, range8(1, 10), single8(0)).isFullSet());
    assert(evalBinary(Instruction::SDiv, single8(128), single8(255)).isFullSet());
    assert(evalBinary(Instruction::SRem, range8(120, 130), range8(254, 0)).isFullSet());
    assert(evalBinary(Instruction::Shl, single8(1), single8(8)).isFullSet());
    assert(evalBinary(Instruction::LShr, single8(1), range8(0, 9)).isFullSet());
    assert(evalBinary(Instruction::AShr, single8(1), range8(7, 10)).isFullSet());
    // Safe division and shifts remain precise.
    assert(evalBinary(Instruction::UDiv, single8(10), single8(2)) == single8(5));
    assert(evalBinary(Instruction::Shl, single8(1), single8(3)) == single8(8));
  }

  // 2. Signed and unsigned comparisons (evalICmp + refineICmp).
  {
    auto a = range8(0, 10);    // [0, 9]
    auto b = range8(10, 20);   // [10, 19]
    assert(evalICmp(ICmpInst::ICMP_ULT, a, b) == ConstantRange(APInt(1, 1)));
    assert(evalICmp(ICmpInst::ICMP_UGT, a, b) == ConstantRange(APInt(1, 0)));
    assert(evalICmp(ICmpInst::ICMP_SLT, a, b) == ConstantRange(APInt(1, 1)));

    // Signed vs unsigned disagree on 255 (-1) vs 0.
    auto negOne = single8(255);
    auto zero = zeroRange(8);
    assert(evalICmp(ICmpInst::ICMP_SLT, negOne, zero) == ConstantRange(APInt(1, 1)));
    assert(evalICmp(ICmpInst::ICMP_ULT, negOne, zero) == ConstantRange(APInt(1, 0)));

    // Two-sided refinement on overlapping ranges.
    auto x = range8(0, 20);
    auto y = range8(10, 30);
    auto refU = refineICmp(ICmpInst::ICMP_UGE, x, y);
    assert(refU.feasible);
    assert(refU.lhs == range8(10, 20));
    assert(refU.rhs == range8(10, 20));

    // Infeasible comparison.
    auto inf = refineICmp(ICmpInst::ICMP_UGT, a, b);
    assert(!inf.feasible);

    // Signed refinement across zero: x in [-10, 10], x <s 0 => [-10, -1].
    auto aroundZero = range8(246, 11);
    auto refS = refineICmp(ICmpInst::ICMP_SLT, aroundZero, zero);
    assert(refS.feasible);
    assert(refS.lhs == range8(246, 0));

    // Equality decided via modular difference even when operand ranges are full.
    auto full = ConstantRange::getFull(8);
    auto diffZero = zeroRange(8);
    auto diffNonZero = range8(1, 5);
    assert(evalICmp(ICmpInst::ICMP_EQ, full, full, &diffZero) == ConstantRange(APInt(1, 1)));
    assert(evalICmp(ICmpInst::ICMP_NE, full, full, &diffZero) == ConstantRange(APInt(1, 0)));
    assert(evalICmp(ICmpInst::ICMP_EQ, full, full, &diffNonZero) == ConstantRange(APInt(1, 0)));
    assert(evalICmp(ICmpInst::ICMP_NE, full, full, &diffNonZero) == ConstantRange(APInt(1, 1)));
    assert(evalICmp(ICmpInst::ICMP_EQ, full, full).isFullSet());
  }

  // 3. Singleton, full, select, join, and narrow.
  {
    auto s1 = single8(5);
    auto s2 = single8(9);
    assert(evalSelect(ConstantRange(APInt(1, 1)), s1, s2) == s1);
    assert(evalSelect(ConstantRange(APInt(1, 0)), s1, s2) == s2);
    assert(evalSelect(ConstantRange::getFull(1), s1, s2) == range8(5, 10));

    auto full = ConstantRange::getFull(8);
    assert(joinRange(full, s1).isFullSet());
    assert(joinRange(range8(0, 10), range8(2, 5)) == range8(0, 10));
    assert(narrowRange(full, range8(0, 10)) == range8(0, 10));
  }

  // 4. Widening convergence: unsigned extrema policy.
  {
    auto cur = single8(1);
    cur = joinOrWiden(cur, single8(2), WidenPolicy::UnsignedExtrema);
    assert(cur == range8(1, 0)); // hi widens to 255 (upper = 0)
    cur = joinOrWiden(cur, single8(0), WidenPolicy::UnsignedExtrema);
    assert(cur.isFullSet()); // lo widens to 0 -> full [0, 0)
    // Fixed point reached.
    assert(joinOrWiden(cur, single8(42), WidenPolicy::UnsignedExtrema) == cur);
  }

  // 5. Widening convergence: signed threshold policy.
  {
    std::vector<APInt> marks = {APInt(8, 0), APInt(8, 10), APInt(8, 20)};
    ArrayRef<APInt> sets[1] = {ArrayRef<APInt>(marks)};
    auto cur = single8(0);
    cur = joinOrWiden(cur, range8(0, 2), WidenPolicy::SignedThresholds, sets);
    assert(cur == range8(0, 11)); // stops at threshold 10
    cur = joinOrWiden(cur, range8(0, 12), WidenPolicy::SignedThresholds, sets);
    assert(cur == range8(0, 21)); // stops at threshold 20
    cur = joinOrWiden(cur, range8(0, 22), WidenPolicy::SignedThresholds, sets);
    assert(cur == range8(0, 128)); // jumps to signed max 127
    // Growing below 0 jumps to signed min -128 (full signed range).
    cur = joinOrWiden(cur, range8(255, 128), WidenPolicy::SignedThresholds, sets);
    assert(cur.isFullSet());
  }

  // 6. Modular differences, projection, wraparound, and write invalidation.
  {
    SparseDifferences<int, 4> diffs;
    // Relate x(1) - y(2) == 1 and y(2) - z(3) == 2.
    diffs.relate(1, 2, single8(1));
    diffs.relate(2, 3, single8(2));
    assert(diffs.find(1, 2) == single8(1));
    assert(diffs.find(2, 1) == single8(255)); // -1 mod 256

    // Full and empty differences are not stored.
    diffs.relate(1, 3, ConstantRange::getFull(8));
    assert(!diffs.find(1, 3).has_value());

    // Transfer w(4) := y(2) + 3 => w - x == 2, w - z == 5.
    auto edges = diffs.shiftedFrom(2, single8(3));
    for (const auto &[z, d] : edges)
      diffs.relate(4, z, d);
    assert(diffs.find(4, 1) == single8(2));
    assert(diffs.find(4, 3) == single8(5));

    // Project known range of x(1) in [0, 5) onto y(2) via x - y == 1 => y in [255, 4).
    auto proj = projectDifference(range8(0, 5), *diffs.find(1, 2), true);
    assert(proj == range8(255, 4));
    // Reverse direction: known y in [0, 5), x - y == 1 => x in [1, 6).
    auto projRev = projectDifference(range8(0, 5), *diffs.find(1, 2), false);
    assert(projRev == range8(1, 6));

    // Write to y(2) invalidates all differences mentioning 2, leaving (4, 1) and (4, 3).
    diffs.forget(2);
    assert(!diffs.find(1, 2).has_value());
    assert(!diffs.find(2, 3).has_value());
    assert(diffs.find(4, 1) == single8(2));
    assert(diffs.find(4, 3) == single8(5));

    // Join with another state widens or drops inconsistent differences.
    bool changed = diffs.joinWith(
        [](int a, int b) -> std::optional<ConstantRange> {
          if (a == 1 && b == 4)
            return single8(253); // 1 - 4 == -3 (was -2)
          return std::nullopt;   // (3, 4) unknown on other path
        },
        WidenPolicy::JoinOnly);
    assert(changed);
    assert(!diffs.find(4, 3).has_value());
    assert(diffs.find(1, 4) == range8(253, 255));

    // Existing pairs still update or erase when the cap is reached.
    SparseDifferences<int, 2> capped;
    capped.relate(1, 2, single8(1));
    capped.relate(2, 3, single8(2));
    assert(capped.size() == 2);
    capped.relate(3, 4, single8(3)); // dropped at cap
    assert(!capped.find(3, 4).has_value());
    capped.relate(1, 2, single8(5)); // existing pair updates at cap
    assert(capped.find(1, 2) == single8(5));
    capped.relate(1, 2, ConstantRange::getFull(8)); // existing pair erased on full
    assert(!capped.find(1, 2).has_value());
    assert(capped.size() == 1);
  }

  std::cout << "numerical_domain: all assertions passed\n";
  return 0;
}
