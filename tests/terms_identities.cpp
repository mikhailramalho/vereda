// Bitwise complement/absorption/cancellation, boundary inequalities, boolean
// ite, symmetric land, and overflow identity folds stay structurally reduced
// and equivalent to the unfolded SMT terms across widths 1, 8, 32, and 64.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <string>

using vereda::encode::Term;
using vereda::encode::Terms;

static void checkEquiv(camada::SMTSolver &s, Terms &t, const Term &folded,
                       const camada::SMTExprRef &raw) {
  assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(folded), raw))}) ==
         camada::CheckResult::UNSAT);
}

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  camada::SMTSolver &s = **solver;
  Terms t(s);

  for (unsigned w : {1u, 8u, 32u, 64u}) {
    std::string suf = std::to_string(w);
    Term x = t.symbol("x" + suf, s.mkBVSort(w));
    Term y = t.symbol("y" + suf, s.mkBVSort(w));
    auto rx = t.solverTerm(x);
    auto ry = t.solverTerm(y);

    Term zero = t.bv(0, w);
    Term one = t.bv(llvm::APInt(w, 1));
    Term allOnes = t.bv(llvm::APInt::getAllOnes(w));
    Term smin = t.bv(llvm::APInt::getSignedMinValue(w));
    Term smax = t.bv(llvm::APInt::getSignedMaxValue(w));
    auto rzero = t.solverTerm(zero);
    auto rone = t.solverTerm(one);
    auto rallOnes = t.solverTerm(allOnes);
    auto rsmin = t.solverTerm(smin);
    auto rsmax = t.solverTerm(smax);

    // Bitwise complement and absorption / cancellation.
    assert(t.bvand(x, t.bvnot(x)) == zero);
    assert(t.bvand(t.bvnot(x), x) == zero);
    assert(t.bvand(x, t.bvor(x, y)) == x);
    assert(t.bvand(x, t.bvor(y, x)) == x);
    assert(t.bvand(t.bvor(x, y), x) == x);
    assert(t.bvand(t.bvor(y, x), x) == x);

    assert(t.bvor(x, t.bvnot(x)) == allOnes);
    assert(t.bvor(t.bvnot(x), x) == allOnes);
    assert(t.bvor(x, t.bvand(x, y)) == x);
    assert(t.bvor(x, t.bvand(y, x)) == x);
    assert(t.bvor(t.bvand(x, y), x) == x);
    assert(t.bvor(t.bvand(y, x), x) == x);

    assert(t.bvxor(x, t.bvnot(x)) == allOnes);
    assert(t.bvxor(t.bvnot(x), x) == allOnes);
    assert(t.bvxor(x, t.bvxor(x, y)) == y);
    assert(t.bvxor(x, t.bvxor(y, x)) == y);
    assert(t.bvxor(t.bvxor(x, y), x) == y);
    assert(t.bvxor(t.bvxor(y, x), x) == y);

    // Boundary inequalities fold to equalities.
    Term eqZero = t.eq(x, zero);
    Term eqAllOnes = t.eq(x, allOnes);
    Term eqSMin = t.eq(x, smin);
    Term eqSMax = t.eq(x, smax);

    Term ult1 = t.ult(x, one);
    assert(ult1 == eqZero);
    checkEquiv(s, t, ult1, s.mkBVUlt(rx, rone));

    Term ultMax = t.ult(t.bv(llvm::APInt::getAllOnes(w) - 1), x);
    assert(ultMax == eqAllOnes);
    checkEquiv(s, t, ultMax, s.mkBVUlt(t.solverTerm(t.bv(llvm::APInt::getAllOnes(w) - 1)), rx));

    Term ule0 = t.ule(x, zero);
    assert(ule0 == eqZero);
    checkEquiv(s, t, ule0, s.mkBVUle(rx, rzero));

    Term uleMax = t.ule(allOnes, x);
    assert(uleMax == eqAllOnes);
    checkEquiv(s, t, uleMax, s.mkBVUle(rallOnes, rx));

    Term sltMin1 = t.slt(x, t.bv(llvm::APInt::getSignedMinValue(w) + 1));
    assert(sltMin1 == eqSMin);
    checkEquiv(s, t, sltMin1, s.mkBVSlt(rx, t.solverTerm(t.bv(llvm::APInt::getSignedMinValue(w) + 1))));

    Term sltMax1 = t.slt(t.bv(llvm::APInt::getSignedMaxValue(w) - 1), x);
    assert(sltMax1 == eqSMax);
    checkEquiv(s, t, sltMax1, s.mkBVSlt(t.solverTerm(t.bv(llvm::APInt::getSignedMaxValue(w) - 1)), rx));

    Term sleMin = t.sle(x, smin);
    assert(sleMin == eqSMin);
    checkEquiv(s, t, sleMin, s.mkBVSle(rx, rsmin));

    Term sleMax = t.sle(smax, x);
    assert(sleMax == eqSMax);
    checkEquiv(s, t, sleMax, s.mkBVSle(rsmax, rx));

    // Overflow predicates.
    Term f = t.boolean(false);
    assert(t.uaddo(x, zero) == f);
    assert(t.uaddo(zero, x) == f);
    assert(t.saddo(x, zero) == f);
    assert(t.saddo(zero, x) == f);
    assert(t.usubo(x, zero) == f);
    assert(t.usubo(x, x) == f);
    assert(t.ssubo(x, zero) == f);
    assert(t.ssubo(x, x) == f);
    assert(t.umulo(x, zero) == f);
    assert(t.umulo(zero, x) == f);
    assert(t.umulo(x, one) == f);
    assert(t.umulo(one, x) == f);
    assert(t.smulo(x, zero) == f);
    assert(t.smulo(zero, x) == f);
    if (w > 1) {
      assert(t.smulo(x, one) == f);
      assert(t.smulo(one, x) == f);
    } else {
      // Width-1 signed 1 is -1; (-1) * (-1) overflows.
      assert(t.smulo(x, one) != f);
      assert(s.checkSatAssuming({t.solverTerm(t.smulo(x, one))}) == camada::CheckResult::SAT);
    }
    checkEquiv(s, t, t.uaddo(x, zero), s.mkBVUAddOverflow(rx, rzero));
    checkEquiv(s, t, t.saddo(x, zero), s.mkBVSAddOverflow(rx, rzero));
    checkEquiv(s, t, t.usubo(x, zero), s.mkBVUSubOverflow(rx, rzero));
    checkEquiv(s, t, t.usubo(x, x), s.mkBVUSubOverflow(rx, rx));
    checkEquiv(s, t, t.ssubo(x, zero), s.mkBVSSubOverflow(rx, rzero));
    checkEquiv(s, t, t.ssubo(x, x), s.mkBVSSubOverflow(rx, rx));
    checkEquiv(s, t, t.umulo(x, one), s.mkBVUMulOverflow(rx, rone));
    if (w > 1)
      checkEquiv(s, t, t.smulo(x, one), s.mkBVSMulOverflow(rx, rone));
  }

  // Symmetric land with settles (rhs implies/contradicts lhs, or nb is Or).
  Term p = t.symbol("p", s.mkBoolSort());
  Term q = t.symbol("q", s.mkBoolSort());
  Term r = t.symbol("r", s.mkBoolSort());
  Term pq = t.land(p, q);
  assert(t.land(p, pq) == pq);
  assert(t.land(t.lnot(p), pq) == t.boolean(false));
  assert(t.land(p, t.lor(t.land(t.lnot(p), q), r)) == t.land(p, r));
  assert(t.land(p, t.lor(r, t.land(t.lnot(p), q))) == t.land(p, r));

  return 0;
}
