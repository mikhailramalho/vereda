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

  // Pointer advance aligns opposite guard orientations, including symbolic
  // offsets. Large offsets and nested choices keep the compact fallback.
  for (unsigned w : {32u, 64u}) {
    Term d = t.symbol("delta" + std::to_string(w), (*solver)->mkBVSort(w));
    Term a = t.concat(t.bv(1, 32), d), b = t.concat(t.bv(2, 32), t.bv(4, w));
    Term choice = t.ite(p, a, b);
    assert(t.advancePointer(choice, t.bv(3, w)) ==
           t.ite(p, t.advancePointer(a, t.bv(3, w)), t.advancePointer(b, t.bv(3, w))));
    assert(t.extract(choice, w - 1, 0) == t.ite(p, d, t.bv(4, w)));
    Term constants = t.ite(p, t.concat(t.bv(1, 32), t.bv(7, w)),
                                  t.concat(t.bv(2, 32), t.bv(5, w)));
    // Intern the offset's equivalent choice on the opposite condition first.
    t.ite(t.lnot(p), t.bv(5, w), t.bv(7, w));
    assert(t.advancePointer(constants, t.bv(3, w)) ==
           t.ite(p, t.concat(t.bv(1, 32), t.bv(10, w)),
                    t.concat(t.bv(2, 32), t.bv(8, w))));
    Term hi = t.ite(p, t.bv(1, 32), t.bv(2, 32));
    Term lo = t.ite(t.lnot(p), t.bv(5, w), t.bv(7, w));
    assert(t.concat(hi, lo) == constants);
    // Non-power-of-two field projection also works with unequal residues.
    // Prime the residue on the opposite guard, as ite interning permits.
    t.ite(t.lnot(p), t.bv(5, w), t.bv(4, w));
    Term off = t.ite(p, t.bv(4, w), t.bv(17, w));
    Term residue = t.urem(off, t.bv(12, w));
    Term index = t.udiv(t.sub(off, residue), t.bv(12, w));
    Term mapped = t.concat(t.bv(3, 32),
        t.add(t.mul(index, t.bv(4, w)), t.sub(residue, t.bv(4, w))));
    assert(mapped == t.ite(p, t.concat(t.bv(3, 32), t.bv(0, w)),
                             t.concat(t.bv(3, 32), t.bv(5, w))));
    Term large = d;
    for (unsigned j = 0; j < 20; ++j)
      large = t.bvxor(large, t.symbol("large" + std::to_string(w) + "." +
                                    std::to_string(j), (*solver)->mkBVSort(w)));
    Term guard, yes, no;
    assert(!t.choice(t.advancePointer(choice, large), guard, yes, no));
    Term raw = t.symbol("raw" + std::to_string(w), (*solver)->mkBVSort(w + 32));
    assert(!t.choice(t.advancePointer(t.ite(p, raw, a), t.bv(3, w)), guard, yes, no));
    Term largeArm = t.concat(t.bv(1, 32), large);
    assert(!t.choice(t.advancePointer(t.ite(p, largeArm, b), d), guard, yes, no));
    Term nested = t.ite(q, choice, t.bv(0, w + 32));
    assert(!t.choice(t.advancePointer(nested, d), guard, yes, no));
  }

  Term z = t.symbol("factor", bv32), zero = t.bv(0, 32);
  Term product = t.mul(t.sub(x, y), z);
  assert(t.mul(z, t.sub(y, x)) == t.sub(zero, product));
  assert(t.sub(zero, t.mul(t.sub(y, x), z)) == product);
  assert(t.mul(t.sub(y, x), x) != t.sub(zero, product));

  // Check all four-bit inputs against a raw multiplier, including
  // differences and products that wrap in signed or unsigned arithmetic.
  auto small = (*solver)->mkBVSort(4);
  Term u = t.symbol("u", small), v = t.symbol("v", small), w = t.symbol("w", small);
  Term first = t.mul(w, t.sub(v, u));
  Term reversed = t.mul(t.sub(u, v), w);
  assert(reversed == t.sub(t.bv(0, 4), first));
  auto raw = (*solver)->mkBVMul((*solver)->mkBVSub(t.solverTerm(u), t.solverTerm(v)),
                                t.solverTerm(w));
  assert((*solver)->checkSatAssuming(
             {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(reversed), raw))}) ==
         camada::CheckResult::UNSAT);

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
