// Division and remainder by constants: x / 1 is x and x % 1 is 0; (x / c1)
// / c2 is x / (c1 * c2), unsigned (0 where the product wraps) and signed for
// positive c1, c2 whose product does not overflow; (x % c1) % c2 is x % c2
// where c2 divides c1, unsigned and signed for positive c1, c2. Every chain
// stays equal to the unfolded term for every x (#708).
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <functional>
#include <string>
#include <vector>

using vereda::encode::Term;
using vereda::encode::Terms;

static void quotientAbstraction() {
  for (unsigned w : {2u, 4u, 8u})
    for (unsigned divisor : {0u, 1u, 2u, 3u, 5u, 7u, 128u, 255u}) {
      if (divisor >= (1u << w))
        continue;
      auto created = vereda::solver::create(camada::SolverKind::Bitwuzla, true);
      assert(created);
      auto &s = **created;
      Terms t(s);
      t.abstractDivisions();
      Term a = t.symbol("dividend", s.mkBVSort(w));
      auto q = t.solverTerm(t.udiv(a, t.bv(divisor, w)));
      auto value = [&](unsigned n) { return t.solverTerm(t.bv(n, w)); };
      auto fixed = [&](unsigned dividend, unsigned quotient) {
        return s.checkSatAssuming({s.mkEqual(t.solverTerm(a), value(dividend)),
                                  s.mkEqual(q, value(quotient))});
      };
      if (!divisor) {
        // Division by zero keeps its old unconstrained abstraction and exact
        // SMT all-ones value; the new unsigned facts must not exclude it.
        assert(t.constraintsEpoch() == 0);
        assert(fixed(0, 0) == camada::CheckResult::SAT);
        s.push();
        t.constrainDivisions();
        assert(fixed(0, 0) == camada::CheckResult::UNSAT);
        s.pop();
        continue;
      }
      // Exhaust every dividend at small widths: no actual quotient is lost.
      for (unsigned n = 0; n < (1u << w); ++n)
        assert(fixed(n, n / divisor) == camada::CheckResult::SAT);
      if ((divisor & (divisor - 1)) == 0) {
        assert(!t.hasAbstractDivisions()); // identity or shift, unchanged
        continue;
      }
      auto exact = s.mkBVUDiv(t.solverTerm(a), value(divisor));
      assert(s.checkSatAssuming({s.mkNot(s.mkEqual(q, exact))}) == camada::CheckResult::UNSAT);
      assert(fixed(0, 1) == camada::CheckResult::UNSAT);
      unsigned cap = ((1u << w) - 1) / divisor;
      unsigned wrapped = ((cap + 1) * divisor) & ((1u << w) - 1);
      assert(fixed(wrapped, cap + 1) == camada::CheckResult::UNSAT);
      assert(fixed(divisor, 0) == camada::CheckResult::UNSAT);
      t.renew();
      assert(fixed(0, 1) == camada::CheckResult::UNSAT);
      assert(fixed(divisor, 0) == camada::CheckResult::UNSAT);
    }
  // Check the whole signed input and output domain, including the minimum
  // signed value as dividend or divisor and the SMT minimum / -1 result.
  for (int d = -8; d <= 7; ++d) {
    if (!d)
      continue;
    auto created = vereda::solver::create(camada::SolverKind::Bitwuzla, true);
    assert(created);
    auto &s = **created;
    Terms t(s);
    t.abstractDivisions();
    Term a = t.symbol("signed_dividend", s.mkBVSort(4));
    Term divisor = t.bv(d, 4);
    auto q = t.solverTerm(t.sdiv(a, divisor));
    auto exact = s.mkBVSDiv(t.solverTerm(a), t.solverTerm(divisor));
    assert(s.checkSatAssuming({s.mkNot(s.mkEqual(q, exact))}) == camada::CheckResult::UNSAT);
    for (int n = -8; n <= 7; ++n)
      assert(s.checkSatAssuming({s.mkEqual(t.solverTerm(a), t.solverTerm(t.bv(n, 4)))})
             == camada::CheckResult::SAT);
  }
  // Remainders and symbolic divisors still require exact confirmation.
  for (unsigned op = 1; op != 4; ++op) {
    auto created = vereda::solver::create(camada::SolverKind::Bitwuzla, true);
    assert(created);
    auto &s = **created;
    Terms t(s);
    t.abstractDivisions();
    Term a = t.symbol("dividend", s.mkBVSort(8));
    Term b = op == 3 ? t.symbol("divisor", s.mkBVSort(8)) : t.bv(3, 8);
    Term result = op == 1 ? t.urem(a, b) :
                  op == 2 ? t.srem(a, b) : t.udiv(a, b);
    auto q = t.solverTerm(result);
    assert(t.constraintsEpoch() == 0);
    auto spurious = [&] {
      return s.checkSatAssuming({s.mkEqual(t.solverTerm(a), t.solverTerm(t.bv(0, 8))),
                                s.mkEqual(t.solverTerm(b), t.solverTerm(t.bv(3, 8))),
                                s.mkEqual(q, t.solverTerm(t.bv(1, 8)))});
    };
    assert(spurious() == camada::CheckResult::SAT);
    s.push();
    t.constrainDivisions();
    assert(spurious() == camada::CheckResult::UNSAT);
    s.pop();
    assert(spurious() == camada::CheckResult::SAT);
  }
}

int main() {
  quotientAbstraction();
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  camada::SMTSolver &s = **solver;
  Terms t(s);
  using Raw = camada::SMTExprRef;
  struct Case {
    std::function<Term(const Term &, const Term &)> build;
    std::function<Raw(const Raw &, const Raw &)> raw;
  };
  std::vector<Case> cases = {
      {[&](const Term &a, const Term &b) { return t.udiv(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVUDiv(a, b); }},
      {[&](const Term &a, const Term &b) { return t.sdiv(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVSDiv(a, b); }},
      {[&](const Term &a, const Term &b) { return t.urem(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVURem(a, b); }},
      {[&](const Term &a, const Term &b) { return t.srem(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVSRem(a, b); }},
  };
  // Proving two dividers equal is slow for a SAT solver beyond 16 bits.
  for (unsigned w : {8u, 16u}) {
    Term x = t.symbol("x" + std::to_string(w), s.mkBVSort(w));
    std::vector<llvm::APInt> cs;
    for (uint64_t v : {1ull, 2ull, 3ull, 6ull, 7ull, 16ull})
      cs.push_back(llvm::APInt(64, v).zextOrTrunc(w));
    cs.push_back(llvm::APInt::getSignedMaxValue(w));
    cs.push_back(llvm::APInt::getSignedMinValue(w));
    cs.push_back(llvm::APInt::getAllOnes(w));
    for (const Case &op : cases)
      for (const llvm::APInt &c1 : cs)
        for (const llvm::APInt &c2 : cs) {
          Term k1 = t.bv(c1), k2 = t.bv(c2);
          Term folded = op.build(op.build(x, k1), k2);
          Raw unfolded = op.raw(op.raw(t.solverTerm(x), t.solverTerm(k1)), t.solverTerm(k2));
          assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(folded), unfolded))}) ==
                 camada::CheckResult::UNSAT);
        }
  }
  Term x = t.symbol("x", s.mkBVSort(8));
  auto k = [&](uint64_t v) { return t.bv(v, 8); };
  assert(t.udiv(x, k(1)) == x);
  assert(t.sdiv(x, k(1)) == x);
  assert(t.urem(x, k(1)) == k(0));
  assert(t.srem(x, k(1)) == k(0));
  assert(t.udiv(t.udiv(x, k(3)), k(5)) == t.udiv(x, k(15)));
  assert(t.udiv(t.udiv(x, k(16)), k(16)) == k(0));
  assert(t.sdiv(t.sdiv(x, k(3)), k(5)) == t.sdiv(x, k(15)));
  assert(t.urem(t.urem(x, k(6)), k(3)) == t.urem(x, k(3)));
  assert(t.srem(t.srem(x, k(6)), k(3)) == t.srem(x, k(3)));
  return 0;
}
