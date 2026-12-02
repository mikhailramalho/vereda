// Trailing zero bits through deep chains of sums, past any fixed depth of
// 32: d(k+1) = d(k) + (d(k) - 8) from x * 8 keeps three low zero bits at
// each of 40 levels, so its low three bits fold to 0 while its fourth bit
// (1 from the first level on) does not; e(k+1) = e(k) + e(k) from y * 8,
// 40 levels, folds the same way in linear time although each level reads
// e(k) twice (2^40 paths).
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
  auto word = (*solver)->mkBVSort(64);
  Term d = t.mul(t.symbol("x", word), t.bv(8, 64));
  for (int i = 0; i < 40; ++i)
    d = t.add(d, t.sub(d, t.bv(8, 64)));
  assert(t.extract(d, 2, 0) == t.bv(0, 3));
  assert(t.extract(d, 3, 0) != t.bv(0, 4));

  Term e = t.mul(t.symbol("y", word), t.bv(8, 64));
  for (int i = 0; i < 40; ++i)
    e = t.add(e, e);
  assert(t.extract(e, 2, 0) == t.bv(0, 3));

  // Local constant folding on (x +/- c1) +/- c2 preserves x verbatim and
  // exposes combined trailing zero bits (#704).
  Term x = t.symbol("p", word), y = t.symbol("q", word);
  Term sum = t.add(x, y);
  assert(t.sub(t.add(sum, t.bv(4, 64)), t.bv(4, 64)) == sum);
  assert(t.add(t.sub(sum, t.bv(4, 64)), t.bv(4, 64)) == sum);
  assert(t.add(t.add(sum, t.bv(4, 64)), t.bv(6, 64)) == t.add(sum, t.bv(10, 64)));
  assert(t.sub(t.sub(sum, t.bv(4, 64)), t.bv(6, 64)) == t.sub(sum, t.bv(10, 64)));
  assert(t.add(t.sub(t.bv(4, 64), x), t.bv(6, 64)) == t.sub(t.bv(10, 64), x));
  assert(t.sub(t.sub(t.bv(10, 64), x), t.bv(4, 64)) == t.sub(t.bv(6, 64), x));
  // Constant minus a local constant chain (#726).
  assert(t.sub(t.bv(10, 64), t.add(x, t.bv(4, 64))) == t.sub(t.bv(6, 64), x));
  assert(t.sub(t.bv(10, 64), t.add(t.bv(4, 64), x)) == t.sub(t.bv(6, 64), x));
  assert(t.sub(t.bv(10, 64), t.sub(x, t.bv(4, 64))) == t.sub(t.bv(14, 64), x));
  assert(t.sub(t.bv(10, 64), t.sub(t.bv(4, 64), x)) == t.add(x, t.bv(6, 64)));
  assert(t.sub(t.bv(4, 64), t.sub(t.bv(4, 64), sum)) == sum);
  Term aligned = t.sub(t.add(t.mul(x, t.bv(8, 64)), t.bv(20, 64)), t.bv(4, 64));
  assert(t.extract(aligned, 2, 0) == t.bv(0, 3));

  // Verify all eight local constant-chain rewrites modulo 2^64 with wrapping
  // constants (c1 = 2^63, c2 = 2^63 + 4).
  Term c1 = t.bv(llvm::APInt(64, uint64_t(1) << 63));
  Term c2 = t.bv(llvm::APInt(64, (uint64_t(1) << 63) + 4));
  auto sx = t.solverTerm(x), sc1 = t.solverTerm(c1), sc2 = t.solverTerm(c2);
  auto checkWrap = [&](Term folded, camada::SMTExprRef raw) {
    assert((*solver)->checkSatAssuming(
               {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(folded), raw))}) ==
           camada::CheckResult::UNSAT);
  };
  checkWrap(t.add(t.add(x, c1), c2), (*solver)->mkBVAdd((*solver)->mkBVAdd(sx, sc1), sc2));
  checkWrap(t.add(t.sub(x, c1), c2), (*solver)->mkBVAdd((*solver)->mkBVSub(sx, sc1), sc2));
  checkWrap(t.add(t.add(c1, x), c2), (*solver)->mkBVAdd((*solver)->mkBVAdd(sc1, sx), sc2));
  checkWrap(t.add(t.sub(c1, x), c2), (*solver)->mkBVAdd((*solver)->mkBVSub(sc1, sx), sc2));
  checkWrap(t.sub(t.add(x, c1), c2), (*solver)->mkBVSub((*solver)->mkBVAdd(sx, sc1), sc2));
  checkWrap(t.sub(t.sub(x, c1), c2), (*solver)->mkBVSub((*solver)->mkBVSub(sx, sc1), sc2));
  checkWrap(t.sub(t.add(c1, x), c2), (*solver)->mkBVSub((*solver)->mkBVAdd(sc1, sx), sc2));
  checkWrap(t.sub(t.sub(c1, x), c2), (*solver)->mkBVSub((*solver)->mkBVSub(sc1, sx), sc2));
  checkWrap(t.sub(c2, t.add(x, c1)), (*solver)->mkBVSub(sc2, (*solver)->mkBVAdd(sx, sc1)));
  checkWrap(t.sub(c2, t.add(c1, x)), (*solver)->mkBVSub(sc2, (*solver)->mkBVAdd(sc1, sx)));
  checkWrap(t.sub(c2, t.sub(x, c1)), (*solver)->mkBVSub(sc2, (*solver)->mkBVSub(sx, sc1)));
  checkWrap(t.sub(c2, t.sub(c1, x)), (*solver)->mkBVSub(sc2, (*solver)->mkBVSub(sc1, sx)));
  return 0;
}
