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
}
