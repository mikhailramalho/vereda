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

int main() {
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
