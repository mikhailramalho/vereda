// Contextual simplification: an ite's arms as its condition sees them, and
// a comparison against an ite pushed into it, so that what the condition
// bounds folds on the other side (#533's signed accumulator summary).
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  auto word = (*solver)->mkBVSort(32);
  Term m = t.symbol("m", word), n = t.symbol("n", word), z = t.symbol("z", word);
  Term zero = t.bv(0, 32), minus7 = t.bv(-7, 32), minus3 = t.bv(-3, 32);
  Term clampM = t.ite(t.slt(m, zero), zero, m), clampN = t.ite(t.slt(n, zero), zero, n);
  Term positive = t.land(t.slt(zero, m), t.slt(zero, n));

  // Given 0 < m and 0 < n, max(m, 0) is m: the arm folds.
  assert(t.ite(positive, clampM, z) == t.ite(positive, m, z));
  // Not given 0 < m, nothing is known about m's sign: the other arm stays.
  assert(t.ite(positive, z, clampM) == t.ite(positive, z, clampM) &&
         t.ite(positive, z, clampM) != t.ite(positive, z, m));

  // The summary -7 - 3 max(m, 0) max(n, 0) against the select
  // 0 < m && 0 < n ? -7 - 3 m n : -7: the comparison goes into the select,
  // where its first arm folds to true.
  Term summary = t.add(minus7, t.mul(t.mul(minus3, clampM), clampN));
  Term product = t.add(minus7, t.mul(t.mul(minus3, m), n));
  Term select = t.ite(positive, product, minus7);
  assert(t.eq(summary, select) == t.ite(positive, t.boolean(true), t.eq(summary, minus7)));
  // The same with the select on the left, and for an ordering.
  assert(t.eq(select, summary) == t.ite(positive, t.boolean(true), t.eq(minus7, summary)));
  assert(t.sle(summary, select) == t.ite(positive, t.boolean(true), t.sle(summary, minus7)));
  return 0;
}
