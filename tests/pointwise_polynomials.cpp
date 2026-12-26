// Exact ring normalization, including coefficient wrap and unsupported atoms.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <string>
using vereda::encode::Term;
using vereda::encode::Terms;
int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  auto &s = **solver;
  Terms t(s);
  t.preserveProductWidths();
  for (unsigned w : {2u, 4u, 8u, 32u, 64u}) {
    Term x = t.symbol("poly" + std::to_string(w), s.mkBVSort(w));
    auto k = [&](uint64_t n) { return t.bv(llvm::APInt(64, n).trunc(w)); };
    Term square = t.mul(x, x);
    Term expanded = t.add(t.add(k(1), t.mul(x, t.bv(-llvm::APInt(w, 2)))), square);
    Term shifted = t.sub(x, k(1));
    assert(t.mul(shifted, shifted) != expanded);
    assert(t.pointwisePolynomial(t.mul(shifted, shifted)) == expanded);
    // A PHI is opaque for pointwise reconstruction but its definition
    // remains an exact identity when proving a loop transition.
    t.polynomialVariable(shifted);
    auto agrees = [&](Term a, Term b) { return t.transitionEquality(t.boolean(true), a, b); };
    assert(agrees(t.mul(shifted, shifted), expanded));
    assert(agrees(t.add(shifted, shifted), t.sub(t.add(x, x), k(2))));
    assert(!agrees(t.add(shifted, shifted), t.sub(t.add(x, x), k(1))));
    // Extracting low bits commutes with multiplication regardless of wrap.
    Term wide = t.zext(x, 1);
    Term previous = t.sub(wide, t.bv(1, w + 1));
    Term product = t.mul(previous, previous);
    assert(agrees(t.extract(product, w - 1, 0), expanded));
    assert(!agrees(t.extract(product, w, 1), expanded));
    // At x == 0 the subtraction below wraps before the zero extension.
    assert(!agrees(t.zext(shifted, 1), previous));
    // Full-width inputs include negative values and wrapping coefficients.
    for (uint64_t a : {0ull, 1ull, 2ull, 7ull, ~0ull}) {
      Term left = t.add(x, k(a)), right = t.sub(x, k(a));
      Term product = t.pointwisePolynomial(t.mul(left, right));
      if (w <= 8) {
        auto raw = s.mkBVMul(s.mkBVAdd(t.solverTerm(x), t.solverTerm(k(a))),
                            s.mkBVSub(t.solverTerm(x), t.solverTerm(k(a))));
        assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(product), raw))}) ==
               camada::CheckResult::UNSAT);
      }
      for (uint64_t b : {0ull, 1ull, 3ull, ~0ull}) {
        Term value = t.substitute(product, x, k(b));
        llvm::APInt av = llvm::APInt(64, a).trunc(w), bv = llvm::APInt(64, b).trunc(w);
        assert(t.constant(value) && *t.constant(value) == (bv + av) * (bv - av));
      }
    }
    // A current counter is atomic even if its SSA value is x+1. Prefix
    // substitution and the reader must name that same square, not different
    // uninterpreted squares related only by an arithmetic recurrence.
    Term next = t.add(x, k(1));
    Term expandedNext = t.add(t.add(k(1), t.mul(x, k(2))), square);
    t.polynomialVariable(next);
    assert(t.mul(next, next) != expandedNext);
    assert(t.substitute(square, x, next) == t.mul(next, next));
    assert(t.pointwisePolynomial(t.mul(next, next)) == t.mul(next, next));
    // Different variables and extension boundaries retain exact semantics.
    Term y = t.symbol("other" + std::to_string(w), s.mkBVSort(w));
    Term mixed = t.mul(t.add(x, k(1)), y);
    auto raw = s.mkBVMul(s.mkBVAdd(t.solverTerm(x), t.solverTerm(k(1))), t.solverTerm(y));
    assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(mixed), raw))}) ==
           camada::CheckResult::UNSAT);
  }
  // A common symbolic product can cancel without proving the entire step.
  // The residual must still enforce the selected stride, including on wrap.
  {
    Term n = t.symbol("stride", s.mkBVSort(8)), i = t.symbol("visit", s.mkBVSort(8));
    Term flag = t.symbol("choose", s.mkBoolSort()), one = t.bv(1, 8);
    Term stride = t.ite(flag, n, one);
    Term actual = t.add(t.mul(i, stride), n), expected = t.mul(t.add(i, one), stride);
    Term residual;
    assert(!t.transitionEquality(t.boolean(true), actual, expected, &residual));
    assert(residual);
    auto full = s.mkEqual(t.solverTerm(actual), t.solverTerm(expected));
    auto differs = s.mkNot(s.mkEqual(t.solverTerm(residual), full));
    assert(s.checkSatAssuming({differs}) == camada::CheckResult::UNSAT);
    assert(s.checkSatAssuming({s.mkNot(t.solverTerm(residual))}) == camada::CheckResult::SAT);
    assert(s.checkSatAssuming({t.solverTerm(residual)}) == camada::CheckResult::SAT);
    assert(!t.transitionEquality(t.boolean(true), actual, n, &residual));
    assert(!residual);
  }
  // Both the chosen frame and the absence of truncation matter.
  {
    Term i = t.symbol("index", s.mkBVSort(8));
    Term written = t.symbol("written", s.mkBoolSort());
    Term lifted = t.zext(t.extract(i, 3, 0), 4);
    Term lhs = t.ite(written, t.mul(lifted, lifted), t.bv(7, 8));
    Term rhs = t.mul(i, i);
    Term required = t.polynomialCondition(lhs, rhs);
    assert(required && !t.isFalse(required));
    auto mismatch = s.mkNot(s.mkEqual(t.solverTerm(lhs), t.solverTerm(rhs)));
    assert(s.checkSatAssuming({t.solverTerm(required), mismatch}) == camada::CheckResult::UNSAT);
    assert(s.checkSatAssuming({t.solverTerm(written), mismatch}) == camada::CheckResult::SAT);
    assert(s.checkSatAssuming({t.solverTerm(t.eq(lifted, i)), mismatch}) == camada::CheckResult::SAT);
    // A constant scale counts as a product here, a shift included.
    for (Term scale : {t.mul(i, t.bv(3, 8)), t.shl(i, t.bv(2, 8))}) {
      Term narrow = t.substitute(scale, i, lifted);
      Term choice = t.ite(written, narrow, t.bv(7, 8));
      Term proof = t.polynomialCondition(choice, scale);
      assert(proof && !t.isFalse(proof));
      auto wrong = s.mkNot(s.mkEqual(t.solverTerm(choice), t.solverTerm(scale)));
      assert(s.checkSatAssuming({t.solverTerm(proof), wrong}) == camada::CheckResult::UNSAT);
    }
    // Without one there is nothing to prove, and no term is built.
    Term sum = t.ite(written, t.add(lifted, t.bv(1, 8)), t.bv(7, 8)), next = t.add(i, t.bv(1, 8));
    size_t terms = t.retainedCount();
    assert(!t.polynomialCondition(sum, next));
    assert(t.retainedCount() == terms);
  }
  Term x = t.symbol("limited.x", s.mkBVSort(64));
  Term shifted = t.add(x, t.bv(1, 64)), dense32 = shifted;
  for (unsigned i = 0; i < 5; ++i)
    dense32 = t.mul(dense32, dense32);
  Term child = t.pointwisePolynomial(dense32);
  Term dense64 = t.mul(dense32, dense32);
  // Degree 64 has 65 nonzero binomial coefficients at width 64. Keep the
  // product of the two normalized children instead of allocating that sum.
  assert(t.pointwisePolynomial(dense64) == t.mul(child, child));
  Term power32 = x;
  for (unsigned i = 0; i < 5; ++i)
    power32 = t.mul(power32, power32);
  Term sparse = t.add(power32, t.bv(1, 64));
  Term degree64 = t.mul(sparse, sparse);
  Term sparseChild = t.pointwisePolynomial(degree64);
  // Degree 65 is refused even though its coefficient count is small.
  assert(t.pointwisePolynomial(t.mul(degree64, x)) == t.mul(sparseChild, x));
  Term repeated = shifted;
  for (unsigned i = 0; i < 16; ++i)
    repeated = t.mul(repeated, repeated);
  Term limited = t.pointwisePolynomial(repeated);
  for (uint64_t n : {0ull, 1ull, 2ull, 3ull, ~0ull})
    assert(t.substitute(limited, x, t.bv(n, 64)) ==
           t.substitute(repeated, x, t.bv(n, 64)));

  // The first user can have the same entry index as the new symbol's
  // birth. Its older operand and a compound replacement remain valid.
  Term index = t.symbol("iteration", s.mkBVSort(64));
  Term first = t.mul(repeated, index);
  assert(t.substitute(first, index, t.bv(1, 64)) == repeated);
  assert(t.substitute(first, repeated, t.bv(1, 64)) == index);

  // Replay can add new reads after observing the first snapshot.
  auto sort = s.mkArraySort(s.mkBVSort(64), s.mkBVSort(64));
  Term a = t.symbol("reads.a", sort), b = t.symbol("reads.b", sort);
  Term call = t.select(a, index);
  t.select(b, x);
  auto initial = t.readIndices(a);
  t.substitute(call, index, x);
  assert(initial == std::vector<Term>{index});
  assert(t.readIndices(a) == std::vector<Term>({index, x}));
  assert(t.readIndices(b) == std::vector<Term>{x});

  // Equality under a guard can be scaled in the modular ring, in either
  // orientation, but a common factor cannot in general be cancelled.
  Terms u(s);
  u.abstractProducts(true);
  for (unsigned w : {4u, 32u, 64u}) {
    auto atom = [&](const char *name) {
      return u.symbol(name + std::to_string(w), s.mkBVSort(w));
    };
    Term x = atom("px"), y = atom("py"), z = atom("pz"), v = atom("pv");
    Term zero = u.bv(0, w), one = u.bv(1, w);
    Term premise = u.eq(v, u.mul(x, y));
    Term lhs = u.add(u.mul(v, z), y), rhs = u.mul(u.add(u.mul(x, z), one), y);
    assert(u.polynomialEquality(premise, lhs, rhs));
    assert(u.polynomialEquality(premise, rhs, lhs));
    assert(!u.polynomialEquality(premise, u.add(lhs, one), rhs));
    Term other = u.eq(z, one);
    assert(!u.polynomialEquality(u.lor(premise, other), lhs, rhs));
    // Neither equality operand needs a product at its root. A shift is
    // a ring scale but must never be inverted to recover discarded bits.
    Term scaled = u.eq(u.shl(v, one), u.shl(u.mul(x, y), one));
    Term sx = u.shl(lhs, one), sy = u.shl(rhs, one);
    assert(u.polynomialEquality(scaled, sx, sy));
    assert(!u.polynomialEquality(scaled, lhs, rhs));
    auto low = [&](Term a, Term b) {
      return u.zext(u.extract(u.bvxor(a, b), w - 2, 0), 1);
    };
    Term congruent = u.eq(low(v, u.mul(x, y)), zero);
    assert(u.polynomialEquality(congruent, low(lhs, rhs), zero));
    assert(!u.polynomialEquality(congruent, lhs, rhs));
    assert(!u.polynomialEquality(congruent, low(u.add(lhs, one), rhs), zero));
    assert(!u.polynomialEquality(premise, u.extract(lhs, w - 1, 1),
                                 u.extract(u.add(rhs, one), w - 1, 1)));
    // Multiplying two choices with the same selector cannot mix arms.
    Term selected = u.mul(u.ite(other, x, y), u.ite(other, z, v));
    Term byArm = u.ite(other, u.mul(x, z), u.mul(y, v));
    assert(u.polynomialEquality(u.boolean(true), selected, byArm));
    assert(!u.polynomialEquality(u.boolean(true), selected, u.add(byArm, one)));
    assert(!u.polynomialEquality(u.boolean(true), u.mul(x, x), x));
    assert(!u.polynomialEquality(u.boolean(true), selected,
                                 u.mul(u.ite(other, x, y), u.ite(premise, z, v))));
    Term flipped = u.bvnot(u.mul(x, y));
    assert(u.polynomialEquality(u.boolean(true), u.add(flipped, u.mul(x, y)), u.bv(-1, w)));
    assert(!u.polynomialEquality(u.boolean(true), u.add(flipped, u.mul(x, y)), zero));
    Term choice = u.ite(other, sx, x);
    assert(u.polynomialEquality(scaled, choice, u.ite(other, sy, x)));
    assert(!u.polynomialEquality(scaled, choice, u.ite(other, sy, y)));
    Term join = u.lor(u.land(premise, other), u.land(premise, u.eq(z, zero)));
    assert(u.polynomialEquality(join, lhs, rhs));
    assert(u.polynomialEquality(u.boolean(true), u.mul(x, u.ite(other, y, z)),
                                u.add(u.mul(x, z), u.ite(other, u.mul(x, u.sub(y, z)), zero))));
    assert(!u.polynomialEquality(u.eq(u.mul(x, y), zero), u.mul(x, z), zero));
    assert(!u.polynomialEquality(u.eq(u.mul(u.mul(x, y), u.bv(2, w)), zero),
                                 u.mul(x, y), zero));
    assert(u.polynomialEquality(u.boolean(true), u.mul(x, u.add(y, z)),
                                u.add(u.mul(x, y), u.mul(x, z))));
  }

  // Widening the decrement before doing it is wrong at INT8_MIN.
  Term small = u.symbol("small", s.mkBVSort(8));
  Term coeff = u.symbol("coeff", s.mkBVSort(16));
  Term narrow = u.mul(coeff, u.sext(u.add(small, u.bv(255, 8)), 8));
  Term wide = u.sub(u.mul(coeff, u.sext(small, 8)), coeff);
  Term positive = u.sgt(small, u.bv(0, 8));
  assert(u.polynomialEquality(positive, narrow, wide));
  assert(!u.polynomialEquality(u.boolean(true), narrow, wide));
  assert(!u.polynomialEquality(u.lor(positive, u.eq(small, u.bv(128, 8))), narrow, wide));
}
