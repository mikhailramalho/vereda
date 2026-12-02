// Division, remainder and masks by powers of two as the shapes the range
// analyses read: x /u 2^k is x >>u k, and x %u 2^k and x & (2^k - 1) are the
// low k bits of x, zero-extended. Each stays equal to the original for every
// x (#708).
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
  camada::SMTSolver &s = **solver;
  Terms t(s);
  auto same = [&](const Term &folded, const camada::SMTExprRef &raw) {
    assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(folded), raw))}) ==
           camada::CheckResult::UNSAT);
  };
  // Dividers beyond 16 bits are slow for a SAT solver to compare.
  for (unsigned w : {8u, 16u}) {
    Term x = t.symbol("x" + std::to_string(w), s.mkBVSort(w));
    for (unsigned k : {1u, 3u, w - 1}) {
      Term c = t.bv(llvm::APInt::getOneBitSet(w, k));
      Term mask = t.bv(llvm::APInt::getLowBitsSet(w, k));
      same(t.udiv(x, c), s.mkBVUDiv(t.solverTerm(x), t.solverTerm(c)));
      same(t.urem(x, c), s.mkBVURem(t.solverTerm(x), t.solverTerm(c)));
      same(t.bvand(x, mask), s.mkBVAnd(t.solverTerm(x), t.solverTerm(mask)));
      same(t.bvand(mask, x), s.mkBVAnd(t.solverTerm(mask), t.solverTerm(x)));
    }
  }
  Term x = t.symbol("x", s.mkBVSort(8));
  auto k = [&](uint64_t v) { return t.bv(v, 8); };
  Term low3 = t.zext(t.extract(x, 2, 0), 5);
  assert(t.udiv(x, k(8)) == t.lshr(x, k(3)));
  assert(t.udiv(t.udiv(x, k(2)), k(4)) == t.lshr(x, k(3)));
  assert(t.urem(x, k(8)) == low3);
  assert(t.bvand(x, k(7)) == low3);
  assert(t.bvand(k(7), x) == low3);
  assert(t.bvand(t.bvand(x, k(0x3f)), k(0x0f)) == t.zext(t.extract(x, 3, 0), 4));
  // A mask that is not the low bits stays an and.
  Term ored = t.bvand(x, k(0x0e));
  assert(ored != t.zext(t.extract(x, 3, 0), 4));
  return 0;
}
