// Verify overflow, extension-comparison, and array-store folding in Terms
// against Bitwuzla's native bitvector/array operators.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <cstdio>

using llvm::APInt;
using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  camada::SMTSolver &s = **solver;
  // The index owns no literals. Exercise width-sensitive lookup, growth,
  // and materialization of saved terms after the walk indices are gone.
  {
    Terms literals(s);
    Term byte = literals.bv(255, 8), word = literals.bv(255, 64);
    assert(byte != word);
    // These 64-bit values have the same 32-bit table hash.
    Term a = literals.bv(111357, 64), b = literals.bv(172917, 64);
    assert(a != b);
    APInt high = APInt::getOneBitSet(129, 128);
    Term wide = literals.bv(high);
    assert(wide != literals.bv(APInt(129, 0)));
    for (unsigned i = 0; i < 4096; ++i)
      literals.bv(i, 32);
    assert(byte == literals.bv(255, 8) && word == literals.bv(255, 64));
    assert(a == literals.bv(111357, 64) && b == literals.bv(172917, 64));
    assert(wide == literals.bv(high));
    literals.releaseWalkTables();
    assert(*literals.constant(wide) == high);
    for (Term x : {byte, word, a, b, wide})
      assert(literals.solverTerm(x)->getWidth() == x.width());
  }
  Terms t(s);

  {
    Term a = t.symbol("arm_a", s.mkBoolSort()), b = t.symbol("arm_b", s.mkBoolSort());
    Term neither = t.lnot(t.lor(a, b));
    for (Term arm : {a, b}) {
      assert(t.isFalse(t.land(arm, neither)));
      assert(t.isFalse(t.land(neither, arm)));
    }
    assert(!t.isFalse(t.land(t.lnot(a), neither)));
  }

  // Siblings can share either conjunct, even across operand positions.
  // Keep pure conjunctions together and ignore duplicate claims.
  {
    Term a = t.symbol("a_guard", s.mkBoolSort());
    Term b = t.symbol("b_guard", s.mkBoolSort());
    Term c = t.symbol("c_guard", s.mkBoolSort());
    Term d = t.symbol("d_guard", s.mkBoolSort());
    Term ab = t.land(a, b);
    Term merged = t.lor(a, c);
    assert(!t.siblingsWithAlternatives({ab, t.land(a, c), t.land(a, d)}));
    assert(!t.siblingsWithAlternatives({ab, ab, merged, t.land(c, d)}));
    assert(t.siblingsWithAlternatives({ab, t.land(a, c), merged}));
    assert(t.siblingsWithAlternatives({ab, merged, t.land(c, b)}));
    assert(t.siblingsWithAlternatives({merged, ab, t.land(b, c)}));
  }

  auto equiv = [&](const char *tag, unsigned w, int64_t cv, const Term &folded,
                   const camada::SMTExprRef &ref) {
    auto diff = s.mkXor(t.solverTerm(folded), ref);
    if (s.checkSatAssuming({diff}) != camada::CheckResult::UNSAT) {
      fprintf(stderr, "MISMATCH %s w=%u cv=%lld\n", tag, w, (long long)cv);
      assert(false);
    }
  };

  {
    Term g = t.symbol("choose_g", s.mkBoolSort()), h = t.symbol("choose_h", s.mkBoolSort());
    Term x = t.symbol("mask_x", s.mkBVSort(16)), c = t.bv(24, 16);
    Term choice = t.ite(g, t.ite(h, t.bv(-1, 16), c), t.bv(7, 16));
    auto a = t.solverTerm(choice), b = t.solverTerm(c);
    equiv("choice", 16, 24, t.ult(choice, c), s.mkBVUlt(a, b));
    equiv("choice", 16, 24, t.sle(c, choice), s.mkBVSle(b, a));
    Term mask = t.bv(0x78, 16), bits = t.bvand(x, mask);
    equiv("mask", 16, 24, t.eq(bits, c), s.mkEqual(t.solverTerm(bits), b));
    assert(t.isFalse(t.eq(bits, t.bv(1, 16))));
    assert(t.isFalse(t.eq(t.bvor(x, mask), c)));
    Term p = t.extract(x, 7, 0), q = t.extract(x, 15, 9);
    Term l = t.sext(p, 8), r = t.sext(q, 9);
    equiv("unequal", 16, -1, t.slt(l, r), s.mkBVSlt(t.solverTerm(l), t.solverTerm(r)));
    equiv("unequal", 16, -1, t.eq(l, r), s.mkEqual(t.solverTerm(l), t.solverTerm(r)));
  }

  // A projection may follow 512 exits if each has a constant arm.
  // Keep distinct high bytes so that the choice itself cannot disappear.
  {
    Term chain = t.bv(0x107, 32);
    for (unsigned i = 1; i <= 513; ++i) {
      Term g = t.symbol("leaf_chain_" + std::to_string(i), s.mkBoolSort());
      Term arm = t.bv(((i + 1) << 8) | 7, 32);
      chain = t.ite(g, arm, chain);
      if (i == 32 || i == 33)
        assert(t.isFalse(t.eq(chain, t.bv(0x178, 32))) == (i == 32));
      if (i >= 512) {
        Term slice = t.extract(chain, 7, 0);
        assert((slice == t.bv(7, 8)) == (i == 512));
        Term masked = t.bvand(chain, t.bv(0xff, 32));
        assert((masked == t.bv(7, 32)) == (i == 512));
      }
    }
  }
  // Seven balanced levels have 127 choices. An extra distinct decision
  // exceeds the comparison state budget, even though the tree is shallow.
  {
    unsigned id = 0;
    auto tree = [&](auto &&self, unsigned depth) -> Term {
      if (!depth) return t.bv(++id, 16);
      Term first = self(self, depth - 1), second = self(self, depth - 1);
      return t.ite(t.symbol("leaf_tree_" + std::to_string(++id), s.mkBoolSort()), first, second);
    };
    Term full = tree(tree, 7);
    Term g = t.symbol("leaf_end", s.mkBoolSort()), end = t.bv(300, 16);
    Term larger = t.ite(g, full, t.bv(256, 16));
    Term cond, yes, no, mid = t.bv(100, 16);
    assert(t.choice(t.ult(full, mid), cond, yes, no));
    assert(!t.choice(t.ult(larger, mid), cond, yes, no));
    assert(t.isFalse(t.eq(full, end)) && !t.isFalse(t.eq(larger, end)));
    Term unknown = t.symbol("leaf_unknown", s.mkBVSort(16));
    Term partial = t.ite(g, tree(tree, 2), unknown);
    equiv("partial", 16, 300, t.ult(partial, end),
          s.mkBVUlt(t.solverTerm(partial), t.solverTerm(end)));
  }

  // Low slices of aligned operands and matching shift pairs.
  for (unsigned w : {8u, 17u, 32u, 64u, 129u}) {
    auto x = t.symbol("slice_x" + std::to_string(w), s.mkBVSort(w));
    auto y = t.symbol("slice_y" + std::to_string(w), s.mkBVSort(w));
    auto sx = t.solverTerm(x);
    auto same = [&](Term actual, const auto &native) {
      auto differs = s.mkNot(s.mkEqual(t.solverTerm(actual), native));
      assert(s.checkSatAssuming({differs}) == camada::CheckResult::UNSAT);
    };
    for (unsigned k : {1u, w / 2, w - 1}) {
      Term amount = t.bv(k, w), aligned = t.shl(y, amount);
      auto shift = t.solverTerm(amount);
      same(t.shl(t.lshr(x, amount), amount), s.mkBVShl(s.mkBVLshr(sx, shift), shift));
      same(t.shl(t.ashr(x, amount), amount), s.mkBVShl(s.mkBVAshr(sx, shift), shift));
      for (Term op : {t.add(aligned, x), t.sub(x, aligned), t.bvor(x, aligned),
                      t.bvxor(aligned, x), t.bvand(t.bvnot(aligned), x)}) {
        Term low = t.extract(op, k - 1, 0);
        assert(low == t.extract(x, k - 1, 0));
        assert(t.concat(t.extract(op, w - 1, k), low) == op);
        same(low, s.mkBVExtract(k - 1, 0, t.solverTerm(op)));
      }
      assert(t.constant(t.extract(t.bvnot(aligned), k - 1, 0))->isAllOnes());
    }
    Term left = t.extract(x, w - 1, w / 2), right = t.extract(x, w / 2 - 1, 0);
    Term tag = t.bv(3, 5);
    same(t.concat(t.concat(tag, left), right), s.mkBVConcat(t.solverTerm(tag), sx));
    same(t.concat(left, t.concat(right, tag)), s.mkBVConcat(sx, t.solverTerm(tag)));
    assert(t.concat(t.concat(x, tag), tag) == t.concat(x, t.bv(99, 10)));
    assert(t.concat(tag, t.concat(tag, x)) == t.concat(t.bv(99, 10), x));
    assert(t.concat(t.bv(0, 5), t.zext(x, 2)) == t.zext(x, 7));
  }
  // Include both signed minima and the boundary where no width is saved.
  for (unsigned w : {1u, 3u, 5u, 8u}) {
    Term a = t.symbol("signed_l" + std::to_string(w), s.mkBVSort(w));
    Term b = t.symbol("signed_r" + std::to_string(w), s.mkBVSort(w + 1));
    for (unsigned n : {2 * w + 1, 32u, 64u}) {
      Term x = t.sext(a, n - w), y = t.sext(b, n - w - 1);
      auto native = s.mkBVMul(t.solverTerm(x), t.solverTerm(y));
      auto same = s.mkEqual(t.solverTerm(t.mul(x, y)), native);
      assert(s.checkSatAssuming({s.mkNot(same)}) == camada::CheckResult::UNSAT);
    }
  }

  // Signed times unsigned must retain the sign even for the minimum
  // signed value times an all-ones unsigned value, in either order.
  for (unsigned w : {2u, 4u, 8u, 13u}) {
    Term a = t.symbol("mixed_l" + std::to_string(w), s.mkBVSort(w));
    Term b = t.symbol("mixed_r" + std::to_string(w), s.mkBVSort(w + 1));
    for (unsigned n : {2 * w + 1, 32u, 64u}) {
      Term x = t.sext(a, n - w), y = t.zext(b, n - w - 1);
      auto native = s.mkBVMul(t.solverTerm(x), t.solverTerm(y));
      for (Term actual : {t.mul(x, y), t.mul(y, x)}) {
        auto same = s.mkEqual(t.solverTerm(actual), native);
        assert(s.checkSatAssuming({s.mkNot(same)}) == camada::CheckResult::UNSAT);
      }
    }
  }

  // The product contains a copy at bit zero and another at bit k.
  // Check truncation, gaps and overlap against the solver's multiplier.
  for (unsigned w : {3u, 8u, 17u, 64u, 129u}) {
    for (unsigned k : {1u, w / 2, w - 1}) {
      Term factor = t.bv(APInt::getOneBitSet(w, k) + 1);
      for (unsigned n : {k, k + 1}) {
        Term part = t.symbol("part_" + std::to_string(w) + "_" + std::to_string(k) +
                                 "_" + std::to_string(n), s.mkBVSort(n));
        Term x = t.zext(part, w - n);
        Term product = t.mul(x, factor);
        assert(product == t.mul(factor, x));
        Term copies = t.concat(t.extract(x, w - k - 1, 0), t.extract(x, k - 1, 0));
        assert((product == copies) == (n == k));
        auto native = s.mkBVMul(t.solverTerm(x), t.solverTerm(factor));
        auto same = s.mkEqual(t.solverTerm(product), native);
        assert(s.checkSatAssuming({s.mkNot(same)}) == camada::CheckResult::UNSAT);
      }
    }
  }

  // Reordered reductions preserve every bit, including carries discarded
  // at the original width. Compare small examples to native solver terms.
  for (unsigned w : {4u, 32u, 64u, 129u}) {
    auto sort = s.mkBVSort(w);
    auto variable = [&](const char *name) {
      return t.symbol(std::string(name) + std::to_string(w), sort);
    };
    Term a = variable("red_a"), b = variable("red_b"), c = variable("red_c");
    Term one = t.bv(1, w), three = t.bv(3, w);
    Term left = t.add(t.add(a, b), c);
    // Use different groupings even if the term builder commutes operands.
    Term right = t.add(b, t.add(c, a));
    auto check = [&](Term x, Term y, bool equal) {
      Term folded = t.eq(x, y);
      assert(t.isTrue(folded) == equal);
      if (w == 4)
        equiv("reduction", w, equal, folded, s.mkEqual(t.solverTerm(x), t.solverTerm(y)));
    };
    check(t.extract(t.sdiv(left, three), 2, 0), t.extract(t.sdiv(right, three), 2, 0), true);
    check(t.udiv(left, three), t.udiv(right, three), true);
    check(t.extract(left, 3, 1), t.extract(right, 2, 0), false);
    check(t.udiv(left, three), t.udiv(right, t.bv(5, w)), false);
    check(t.add(t.add(a, t.bv(APInt::getAllOnes(w))), t.add(b, one)), t.add(b, a), true);
    check(t.bvxor(a, t.bvxor(b, t.bvxor(a, c))), t.bvxor(b, c), true);
    check(t.bvxor(a, t.bvxor(b, c)), t.bvxor(b, c), false);
  }
  {
    auto sort = s.mkBVSort(32);
    Term a = t.symbol("duplicate_a", sort), b = t.symbol("duplicate_b", sort);
    Term left = a, right = b;
    for (int i = 0; i < 64; ++i) {
      Term x = t.symbol("summand" + std::to_string(i), sort);
      left = t.add(left, x);
      right = t.add(right, x);
    }
    // Same set of leaves but different multiplicities.
    assert(!t.isTrue(t.eq(t.add(t.add(left, b), a), t.add(t.add(right, a), b))));
  }

  // The same modular increment on each side of a difference cancels,
  // including across opposite guard orientations and commuted addends.
  {
    auto sort = s.mkBVSort(4);
    Term a = t.symbol("initial_a", sort), b = t.symbol("initial_b", sort);
    Term d = t.symbol("increment", sort), one = t.bv(1, 4);
    Term g = t.symbol("update", s.mkBoolSort()), h = t.symbol("other", s.mkBoolSort());
    Term initial = t.sub(a, b);
    auto check = [&](Term lhs, Term rhs, bool preserves) {
      Term folded = t.sub(lhs, rhs);
      auto raw = s.mkBVSub(t.solverTerm(lhs), t.solverTerm(rhs));
      auto differs = [&](Term value) {
        return s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(value), raw))});
      };
      assert(differs(folded) == camada::CheckResult::UNSAT);
      if (preserves)
        assert(folded == initial);
      else
        assert(differs(initial) == camada::CheckResult::SAT);
    };
    Term left = t.ite(g, t.add(d, a), t.add(a, one));
    Term right = t.add(b, d), inc = t.add(b, one);
    check(left, t.ite(t.lnot(g), inc, right), true);
    check(left, t.ite(g, right, b), false);
    check(left, t.ite(h, right, inc), false);
    check(left, t.ite(g, inc, right), false);

    // Each arm shares the previous pair. Revisiting it down both edges
    // would exhaust the fold budget before reaching the initial values.
    Term x = a, y = b;
    for (unsigned i = 0; i < 24; ++i) {
      Term guard = t.symbol("step_" + std::to_string(i), s.mkBoolSort());
      x = t.ite(guard, t.add(x, one), x);
      y = t.ite(guard, t.add(y, one), y);
    }
    assert(t.sub(x, y) == initial);
  }

  // 1. Overflow predicates: constant operands across widths 1, 2, 4, 8.
  for (unsigned w : {1u, 2u, 4u, 8u}) {
    auto sort = s.mkBVSort(w);
    Term x = t.symbol("x_" + std::to_string(w), sort);
    Term y = t.symbol("y_" + std::to_string(w), sort);
    auto sx = t.solverTerm(x), sy = t.solverTerm(y);

    // usubo(x, y) == ult(x, y)
    assert(t.usubo(x, y) == t.ult(x, y));
    equiv("usubo_xy", w, -1, t.usubo(x, y), s.mkBVUSubOverflow(sx, sy));
    // ssubo(x, x) == false
    assert(t.isFalse(t.ssubo(x, x)));

    unsigned limit = 1u << w;
    unsigned step = w <= 4 ? 1u : 17u;
    for (unsigned cv = 0; cv < limit; cv += step) {
      APInt ap(w, cv);
      Term c = t.bv(ap);
      auto sc = t.solverTerm(c);
      equiv("addCarry", w, cv, t.addCarry(x, c), s.mkBVUAddOverflow(sx, sc));
      equiv("ov_L46", w, (int64_t)cv, t.uaddo(x, c), s.mkBVUAddOverflow(sx, sc));
      equiv("ov_L47", w, (int64_t)cv, t.uaddo(c, x), s.mkBVUAddOverflow(sc, sx));
      equiv("ext_L48", 8, cv, t.saddo(x, c), s.mkBVSAddOverflow(sx, sc));
      equiv("ext_L49", 8, cv, t.saddo(c, x), s.mkBVSAddOverflow(sc, sx));
      equiv("ov_L50", w, (int64_t)cv, t.usubo(x, c), s.mkBVUSubOverflow(sx, sc));
      equiv("ov_L51", w, (int64_t)cv, t.usubo(c, x), s.mkBVUSubOverflow(sc, sx));
      equiv("ov_L52", w, (int64_t)cv, t.ssubo(x, c), s.mkBVSSubOverflow(sx, sc));
      equiv("ov_L53", w, (int64_t)cv, t.ssubo(c, x), s.mkBVSSubOverflow(sc, sx));
      equiv("ov_L54", w, (int64_t)cv, t.umulo(x, c), s.mkBVUMulOverflow(sx, sc));
      equiv("ov_L55", w, (int64_t)cv, t.umulo(c, x), s.mkBVUMulOverflow(sc, sx));
      equiv("ov_L56", w, (int64_t)cv, t.smulo(x, c), s.mkBVSMulOverflow(sx, sc));
      equiv("ov_L57", w, (int64_t)cv, t.smulo(c, x), s.mkBVSMulOverflow(sc, sx));
    }
    // Also explicitly test signed min/max and -2/-1/0/1/2 for w == 8.
    if (w == 8) {
      for (int v : {-128, -127, -64, -2, -1, 0, 1, 2, 64, 126, 127}) {
        Term c = t.bv(v, w);
        auto sc = t.solverTerm(c);
        equiv("ext_L64", 8, v, t.saddo(x, c), s.mkBVSAddOverflow(sx, sc));
        equiv("ov_L65", w, (int64_t)v, t.ssubo(x, c), s.mkBVSSubOverflow(sx, sc));
        equiv("ov_L66", w, (int64_t)v, t.ssubo(c, x), s.mkBVSSubOverflow(sc, sx));
        equiv("ov_L67", w, (int64_t)v, t.smulo(x, c), s.mkBVSMulOverflow(sx, sc));
        equiv("ov_L68", w, (int64_t)v, t.smulo(c, x), s.mkBVSMulOverflow(sc, sx));
      }
    }
  }

  // 2. Extension-safe overflow predicates.
  {
    Term a4 = t.symbol("a4", s.mkBVSort(4));
    Term b4 = t.symbol("b4", s.mkBVSort(4));
    assert(t.isFalse(t.uaddo(t.zext(a4, 1), t.zext(b4, 1))));
    assert(t.isFalse(t.saddo(t.sext(a4, 1), t.sext(b4, 1))));
    assert(t.isFalse(t.ssubo(t.sext(a4, 1), t.sext(b4, 1))));
    assert(t.isFalse(t.umulo(t.zext(a4, 4), t.zext(b4, 4))));
    assert(t.isFalse(t.smulo(t.sext(a4, 4), t.sext(b4, 4))));
    // Nested sext folding
    assert(t.sext(t.sext(a4, 2), 3) == t.sext(a4, 5));
    assert(t.sext(t.zext(a4, 2), 3) == t.zext(a4, 5));
  }

  // 3. Narrowed comparisons over zext / sext.
  {
    Term a4 = t.symbol("ca4", s.mkBVSort(4));
    Term b4 = t.symbol("cb4", s.mkBVSort(4));
    Term za = t.zext(a4, 4), zb = t.zext(b4, 4);
    Term sa = t.sext(a4, 4), sb = t.sext(b4, 4);
    auto sza = s.mkBVZeroExt(t.solverTerm(a4), 4);
    auto szb = s.mkBVZeroExt(t.solverTerm(b4), 4);
    auto ssa = s.mkBVSignExt(t.solverTerm(a4), 4);
    auto ssb = s.mkBVSignExt(t.solverTerm(b4), 4);

    assert(t.eq(za, zb) == t.eq(a4, b4));
    assert(t.eq(sa, sb) == t.eq(a4, b4));
    assert(t.ult(za, zb) == t.ult(a4, b4));
    assert(t.ule(za, zb) == t.ule(a4, b4));
    assert(t.slt(sa, sb) == t.slt(a4, b4));
    assert(t.sle(sa, sb) == t.sle(a4, b4));
    assert(t.slt(za, zb) == t.ult(a4, b4));
    assert(t.sle(za, zb) == t.ule(a4, b4));

    for (unsigned cv = 0; cv < 256; cv += 5) {
      Term c = t.bv(APInt(8, cv));
      auto sc = t.solverTerm(c);
      equiv("ext_L110", 8, cv, t.eq(za, c), s.mkEqual(sza, sc));
      equiv("ext_L111", 8, cv, t.eq(c, za), s.mkEqual(sc, sza));
      equiv("ext_L112", 8, cv, t.eq(sa, c), s.mkEqual(ssa, sc));
      equiv("ext_L113", 8, cv, t.eq(c, sa), s.mkEqual(sc, ssa));
      equiv("ext_L114", 8, cv, t.ult(za, c), s.mkBVUlt(sza, sc));
      equiv("ext_L115", 8, cv, t.ult(c, za), s.mkBVUlt(sc, sza));
      equiv("ext_L116", 8, cv, t.ule(za, c), s.mkBVUle(sza, sc));
      equiv("ext_L117", 8, cv, t.ule(c, za), s.mkBVUle(sc, sza));
      equiv("ext_L118", 8, cv, t.slt(sa, c), s.mkBVSlt(ssa, sc));
      equiv("ext_L119", 8, cv, t.slt(c, sa), s.mkBVSlt(sc, ssa));
      equiv("ext_L120", 8, cv, t.sle(sa, c), s.mkBVSle(ssa, sc));
      equiv("ext_L121", 8, cv, t.sle(c, sa), s.mkBVSle(sc, ssa));
    }
  }

  // 4. Terms::store shadowed and no-op folding.
  {
    auto idxSort = s.mkBVSort(8);
    auto valSort = s.mkBVSort(8);
    Term arr = t.symbol("arr", s.mkArraySort(idxSort, valSort));
    Term i = t.symbol("i", idxSort);
    Term v1 = t.symbol("v1", valSort);
    Term v2 = t.symbol("v2", valSort);
    assert(t.store(arr, i, t.select(arr, i)) == arr);
    assert(t.store(t.store(arr, i, v1), i, v2) == t.store(arr, i, v2));
  }

  return 0;
}
