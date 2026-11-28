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
  // Sums are linear forms: x + 2x is 3x, y - x + x is y, (x + y) - (y + x)
  // is 0, and a constant times a sum distributes.
  assert(t.add(x, t.mul(x, t.bv(2, 32))) == t.mul(x, three));
  assert(t.add(t.sub(y, x), x) == y);
  assert(t.sub(t.add(x, y), t.add(y, x)) == t.bv(0, 32));
  assert(t.mul(t.add(x, y), three) == t.add(t.mul(three, y), t.mul(x, three)));
  // Shifts by constants are products and quotients; constant divisions merge.
  assert(t.shl(x, t.bv(2, 32)) == t.mul(x, t.bv(4, 32)));
  assert(t.lshr(x, t.bv(3, 32)) == t.udiv(x, t.bv(8, 32)));
  assert(t.udiv(t.udiv(x, three), t.bv(5, 32)) == t.udiv(x, t.bv(15, 32)));
  assert(t.udiv(t.udiv(x, t.bv(0x10000, 32)), t.bv(0x10000, 32)) == t.bv(0, 32));
  assert(t.sdiv(t.sdiv(x, three), t.bv(5, 32)) == t.sdiv(x, t.bv(15, 32)));
  assert(t.sdiv(t.sdiv(x, t.bv(-1, 32)), t.bv(2, 32)) != t.sdiv(x, t.bv(-2, 32)));
  assert(t.urem(t.urem(x, t.bv(12, 32)), t.bv(4, 32)) == t.urem(x, t.bv(4, 32)));
  assert(t.srem(t.srem(x, t.bv(12, 32)), t.bv(4, 32)) == t.srem(x, t.bv(4, 32)));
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
