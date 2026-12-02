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

  // Constant left shifts contribute trailing zero bits (#705).
  Term z = t.symbol("z", word), k = t.symbol("k", word);
  Term s3 = t.shl(z, t.bv(3, 64));
  assert(t.extract(s3, 2, 0) == t.bv(0, 3));
  assert(t.extract(s3, 3, 0) != t.bv(0, 4));
  Term s5 = t.shl(t.mul(z, t.bv(4, 64)), t.bv(3, 64));
  assert(t.extract(s5, 4, 0) == t.bv(0, 5));
  assert(t.extract(s5, 5, 0) != t.bv(0, 6));
  Term sOver = t.shl(z, t.bv(64, 64));
  assert(t.extract(sOver, 62, 0) == t.bv(0, 63));
  assert(t.extract(sOver, 63, 63) == t.bv(0, 1));
  assert(t.extract(t.shl(z, k), 0, 0) != t.bv(0, 1));

  // Bitwise ops, extensions, and choices propagate trailing zeros.
  Term masked = t.bvand(z, t.bv(~int64_t(7), 64));
  assert(t.extract(masked, 2, 0) == t.bv(0, 3));
  assert(t.extract(masked, 3, 0) != t.bv(0, 4));
  Term ored = t.bvor(s3, t.bv(16, 64));
  assert(t.extract(ored, 2, 0) == t.bv(0, 3));
  assert(t.extract(ored, 3, 0) != t.bv(0, 4));
  Term xored = t.bvxor(s3, t.bv(16, 64));
  assert(t.extract(xored, 2, 0) == t.bv(0, 3));
  assert(t.extract(xored, 3, 0) != t.bv(0, 4));
  Term narrow = t.shl(t.symbol("n32", (*solver)->mkBVSort(32)), t.bv(2, 32));
  assert(t.extract(t.zext(narrow, 32), 1, 0) == t.bv(0, 2));
  assert(t.extract(t.sext(narrow, 32), 1, 0) == t.bv(0, 2));
  Term cond = t.symbol("aligned_c", (*solver)->mkBoolSort());
  Term chosen = t.ite(cond, s3, masked);
  assert(t.extract(chosen, 2, 0) == t.bv(0, 3));
  assert(t.extract(chosen, 3, 0) != t.bv(0, 4));
  return 0;
}
