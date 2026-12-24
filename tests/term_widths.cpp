// Exhaust the folds that read a term's signed range at small widths.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>

using llvm::APInt;
using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  auto &s = **solver;
  Terms t(s);
  auto raw = [&](Term term) { return t.solverTerm(term); };
  auto same = [&](Term folded, camada::SMTExprRef exact) {
    assert(s.checkSatAssuming({s.mkNot(s.mkEqual(raw(folded), exact))}) ==
           camada::CheckResult::UNSAT);
  };
  Term g = t.symbol("g", s.mkBoolSort()), h = t.symbol("h", s.mkBoolSort());
  Term i = t.symbol("i", s.mkBoolSort()), j = t.symbol("j", s.mkBoolSort());
  // A choice of lo, hi and a value between them, whose arms are not all
  // constant to lift, so that only its signed range is known.
  auto between = [&](Term p, Term q, int lo, int hi, unsigned w) {
    return t.ite(p, t.bv(lo, w), t.ite(q, t.bv(hi, w), t.bv((lo + hi) / 2, w)));
  };

  // Every pair of signed intervals, the minimum and -1 included.
  for (unsigned w = 1; w <= 4; ++w) {
    int min = -(1 << (w - 1)), max = (1 << (w - 1)) - 1, mask = (1 << w) - 1;
    for (int alo = min; alo <= max; ++alo)
      for (int ahi = alo; ahi <= max; ++ahi)
        for (int blo = min; blo <= max; ++blo)
          for (int bhi = blo; bhi <= max; ++bhi) {
            Term a = between(g, h, alo, ahi, w), b = between(i, j, blo, bhi, w);
            bool sadd = false, ssub = false, smul = false, uadd = false, umul = false;
            for (int x : {alo, (alo + ahi) / 2, ahi})
              for (int y : {blo, (blo + bhi) / 2, bhi}) {
                auto wraps = [&](int v) { return v < min || v > max; };
                sadd |= wraps(x + y);
                ssub |= wraps(x - y);
                smul |= wraps(x * y);
                uadd |= (x & mask) + (y & mask) > mask;
                umul |= (x & mask) * (y & mask) > mask;
              }
            // The extremes decide the signed tests, so those fold exactly.
            assert(t.isFalse(t.saddo(a, b)) == !sadd);
            assert(t.isFalse(t.ssubo(a, b)) == !ssub);
            assert(t.isFalse(t.smulo(a, b)) == !smul);
            assert(!t.isFalse(t.uaddo(a, b)) || !uadd);
            assert(!t.isFalse(t.umulo(a, b)) || !umul);
          }
  }

  // A nonzero minus one divisor, a zero divisor and the minimum are among
  // these, as are intervals that need every bit.
  auto arithmetic = [&](Term a, Term b) {
    same(t.mul(a, b), s.mkBVMul(raw(a), raw(b)));
    same(t.sdiv(a, b), s.mkBVSDiv(raw(a), raw(b)));
    same(t.srem(a, b), s.mkBVSRem(raw(a), raw(b)));
  };
  for (unsigned w : {1u, 2u, 3u, 5u}) {
    std::vector<int> ends;
    for (int v = -(1 << (w - 1)); v < 1 << (w - 1); ++v)
      if (w < 5 || v == -16 || v == -9 || (v >= -3 && v <= 2) || v == 7 || v == 15)
        ends.push_back(v);
    for (int alo : ends)
      for (int ahi : ends)
        for (int blo : ends)
          for (int bhi : ends)
            if (alo <= ahi && blo <= bhi)
              arithmetic(between(g, h, alo, ahi, w), between(i, j, blo, bhi, w));
  }
  // Ranges of symbolic values, sums that wrap past the sign bit among them.
  for (unsigned w : {4u, 5u}) {
    Term x = t.symbol("x" + std::to_string(w), s.mkBVSort(w));
    Term y = t.symbol("y" + std::to_string(w), s.mkBVSort(w));
    Term low = t.zext(t.extract(x, 1, 0), w - 2);
    for (int m = 1; m < 1 << w; ++m) {
      Term k = t.bv(m, w), a = t.srem(x, k);
      arithmetic(low, k);
      for (Term b : {t.srem(y, t.bv(3, w)), t.sext(t.extract(y, 1, 0), w - 2), low}) {
        arithmetic(a, b);
        arithmetic(b, a);
        arithmetic(t.add(a, k), b);
        same(t.saddo(a, b), s.mkBVSAddOverflow(raw(a), raw(b)));
        same(t.ssubo(b, a), s.mkBVSSubOverflow(raw(b), raw(a)));
        same(t.smulo(a, b), s.mkBVSMulOverflow(raw(a), raw(b)));
        same(t.smulo(a, t.bv(-1, w)), s.mkBVSMulOverflow(raw(a), raw(t.bv(-1, w))));
      }
    }
  }
  // Products and quotients take the width their signed ranges need.
  {
    Term x = t.symbol("x", s.mkBVSort(32)), y = t.symbol("y", s.mkBVSort(32));
    Term a = t.srem(x, t.bv(100, 32)), b = t.srem(y, t.bv(9, 32));
    auto narrow = [&](Term v, unsigned w) { return t.extract(v, w - 1, 0); };
    assert(t.mul(a, b) == t.sext(t.mul(narrow(a, 13), narrow(b, 13)), 19));
    assert(t.sdiv(a, b) == t.sext(t.sdiv(narrow(a, 9), narrow(b, 9)), 23));
    Term byte = t.zext(t.extract(x, 7, 0), 24);
    assert(t.sdiv(byte, t.bv(-3, 32)) == t.sext(t.sdiv(narrow(byte, 9), t.bv(-3, 9)), 23));
    // No path fact may enter the shared term.
    auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
      return v == x || v == y ? std::optional(Terms::Bounds{0, 3, 0, 3}) : std::nullopt;
    };
    assert(t.decide(t.smulo(x, y), known) == 0);
    assert(!t.isFalse(t.smulo(x, y)));
    same(t.mul(x, y), s.mkBVMul(raw(x), raw(y)));
    // A constant operand turns the test into a comparison, at times with
    // one value only.
    for (int c : {1, -1}) {
      assert(t.isFalse(t.saddo(a, t.bv(c, 32))) && t.isFalse(t.ssubo(a, t.bv(c, 32))));
      assert(t.isFalse(t.smulo(a, t.bv(c, 32))));
    }
  }
}
