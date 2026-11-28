// Normal forms for commutative operations (#535): equal sums, products,
// masks and comparisons written in another order or grouping are one term,
// so the solver never has to prove the operation commutative.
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
  Term x = t.symbol("x", word), y = t.symbol("y", word), z = t.symbol("z", word);
  Term three = t.bv(3, 32);

  // (3x)y, x(3y), (yx)3 and 3(xy) are one product.
  Term p = t.mul(t.mul(three, x), y);
  assert(p == t.mul(x, t.mul(three, y)));
  assert(p == t.mul(t.mul(y, x), three));
  assert(p == t.mul(three, t.mul(x, y)));
  // Constants fold across the chain: (2x)(3y) is 6xy.
  assert(t.mul(t.mul(t.bv(2, 32), x), t.mul(three, y)) == t.mul(t.mul(x, y), t.bv(6, 32)));
  // Sums alike, and x - 5 is x + (-5).
  Term s = t.add(t.add(x, t.bv(1, 32)), t.add(z, y));
  assert(s == t.add(t.add(y, t.add(t.bv(1, 32), z)), x));
  assert(t.sub(x, t.bv(5, 32)) == t.add(t.bv(-5, 32), x));
  assert(t.sub(t.add(x, t.bv(7, 32)), t.bv(7, 32)) == x);
  // Masks: and and or drop repeats, xor drops pairs.
  assert(t.bvand(x, t.bvand(y, x)) == t.bvand(y, x));
  assert(t.bvor(t.bvor(x, y), t.bvor(y, z)) == t.bvor(z, t.bvor(x, y)));
  assert(t.bvxor(x, t.bvxor(y, x)) == y);
  assert(t.bvand(t.bvand(x, t.bv(0xF0, 32)), t.bv(0x3C, 32)) == t.bvand(t.bv(0x30, 32), x));
  // Comparisons and overflow checks of two operands, in one order.
  assert(t.eq(x, y) == t.eq(y, x));
  assert(t.eq(three, x) == t.eq(x, three));
  assert(t.uaddo(x, y) == t.uaddo(y, x));
  assert(t.smulo(p, z) == t.smulo(z, p));
  // A negated condition swaps the arms.
  Term c = t.ult(x, y);
  assert(t.ite(t.lnot(c), x, z) == t.ite(c, z, x));
  return 0;
}
