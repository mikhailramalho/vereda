// Commutative binary operations and negated-condition ites reuse an
// already-interned node in the opposite operand order via memoFind without
// reordering the first-built shape (#535).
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
  auto bv32 = (*solver)->mkBVSort(32);
  auto bSort = (*solver)->mkBoolSort();

  Term x = t.symbol("x", bv32), y = t.symbol("y", bv32);
  Term p = t.symbol("p", bSort), q = t.symbol("q", bSort);

  // Commutative bitvector ops reuse the first-built node when operands swap.
  Term xyAdd = t.add(x, y);
  assert(t.add(y, x) == xyAdd);
  Term lhs, rhs;
  assert(t.isAdd(xyAdd, lhs, rhs) && lhs == x && rhs == y);
  assert(t.isTrue(t.eq(t.add(x, y), t.add(y, x))));
  assert(t.sub(t.add(x, y), t.add(y, x)) == t.bv(0, 32));

  assert(t.mul(x, y) == t.mul(y, x));
  assert(t.bvand(x, y) == t.bvand(y, x));
  assert(t.bvor(x, y) == t.bvor(y, x));
  assert(t.bvxor(x, y) == t.bvxor(y, x));

  // Putting a lone constant on the right preserves udiv/urem's (x * c) / c folds
  // even when c * x is built first.
  Term bx = t.symbol("bx", bv32);
  t.bound(bx, 100);
  Term m4 = t.mul(t.bv(4, 32), bx);
  assert(t.mul(bx, t.bv(4, 32)) == m4);
  assert(t.udiv(t.mul(bx, t.bv(4, 32)), t.bv(4, 32)) == bx);
  assert(t.urem(t.mul(bx, t.bv(4, 32)), t.bv(4, 32)) == t.bv(0, 32));
  Term m3 = t.mul(t.bv(3, 32), bx);
  assert(t.mul(bx, t.bv(3, 32)) == m3);
  assert(t.udiv(t.mul(bx, t.bv(3, 32)), t.bv(3, 32)) == bx);
  assert(t.urem(t.mul(bx, t.bv(3, 32)), t.bv(3, 32)) == t.bv(0, 32));

  // Commutative comparisons, Boolean xor, and overflow predicates.
  Term eqXY = t.eq(x, y);
  assert(t.eq(y, x) == eqXY);
  assert(t.isFalse(t.land(eqXY, t.lnot(t.eq(y, x)))));
  assert(t.lxor(p, q) == t.lxor(q, p));
  assert(t.uaddo(x, y) == t.uaddo(y, x));
  assert(t.saddo(x, y) == t.saddo(y, x));
  assert(t.umulo(x, y) == t.umulo(y, x));
  assert(t.smulo(x, y) == t.smulo(y, x));

  // Non-commutative subtraction overflow must not share across swapped operands.
  assert(t.usubo(x, y) != t.usubo(y, x));
  assert(t.ssubo(x, y) != t.ssubo(y, x));

  // Negated-condition ite reuses in both directions: ite(p, x, y) <-> ite(!p, y, x).
  Term ite1 = t.ite(p, x, y);
  assert(t.ite(t.lnot(p), y, x) == ite1);
  assert(t.isTrue(t.eq(ite1, t.ite(t.lnot(p), y, x))));

  Term ite2 = t.ite(t.lnot(q), x, y);
  assert(t.ite(q, y, x) == ite2);

  // Verify Bitwuzla equivalence of negated-condition ite reuse.
  auto rawIte = (*solver)->mkIte(t.solverTerm(q), t.solverTerm(y), t.solverTerm(x));
  assert((*solver)->checkSatAssuming(
             {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(ite2), rawIte))}) ==
         camada::CheckResult::UNSAT);
  return 0;
}
