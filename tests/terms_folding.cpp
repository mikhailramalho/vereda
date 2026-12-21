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
  Terms t(s);

  auto equiv = [&](const char *tag, unsigned w, int64_t cv, const Term &folded,
                   const camada::SMTExprRef &ref) {
    auto diff = s.mkXor(t.solverTerm(folded), ref);
    if (s.checkSatAssuming({diff}) != camada::CheckResult::UNSAT) {
      fprintf(stderr, "MISMATCH %s w=%u cv=%lld\n", tag, w, (long long)cv);
      assert(false);
    }
  };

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
