// (x op c1) op c2 folds to x op (c1 op c2) for mul, and, or and xor, with
// the constants on either side, and stays equal to the unfolded term for
// every x, constants that wrap included (#708).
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
    std::function<llvm::APInt(const llvm::APInt &, const llvm::APInt &)> fold;
  };
  std::vector<Case> cases = {
      {[&](const Term &a, const Term &b) { return t.mul(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVMul(a, b); },
       [](const llvm::APInt &a, const llvm::APInt &b) { return a * b; }},
      {[&](const Term &a, const Term &b) { return t.bvand(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVAnd(a, b); },
       [](const llvm::APInt &a, const llvm::APInt &b) { return a & b; }},
      {[&](const Term &a, const Term &b) { return t.bvor(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVOr(a, b); },
       [](const llvm::APInt &a, const llvm::APInt &b) { return a | b; }},
      {[&](const Term &a, const Term &b) { return t.bvxor(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVXor(a, b); },
       [](const llvm::APInt &a, const llvm::APInt &b) { return a ^ b; }},
  };
  // Proving two 64-bit products equal is slow for a SAT solver even by
  // constants, so mul is checked up to 16 bits; the bitwise operations at 64.
  for (unsigned w : {1u, 8u, 16u, 64u}) {
    Term x = t.symbol("x" + std::to_string(w), s.mkBVSort(w));
    std::vector<llvm::APInt> cs;
    for (uint64_t v : {0ull, 1ull, 3ull, 5ull})
      cs.push_back(llvm::APInt(64, v).zextOrTrunc(w));
    cs.push_back(llvm::APInt::getAllOnes(w));
    cs.push_back(llvm::APInt::getSignedMinValue(w));
    cs.push_back(llvm::APInt::getSignedMinValue(w) + 1);
    for (const Case &op : cases)
      for (const llvm::APInt &c1 : cs) {
        if (w > 16 && &op == &cases[0])
          break;
        for (const llvm::APInt &c2 : cs) {
          Term k1 = t.bv(c1), k2 = t.bv(c2);
          Term expected = op.build(x, t.bv(op.fold(c1, c2)));
          Term right = op.build(op.build(x, k1), k2), left = op.build(k2, op.build(k1, x));
          assert(right == expected);
          // With 0, 1 or all ones, an identity returns the inner term as
          // built, its constant still on the left: compared by value only.
          auto plain = [](const llvm::APInt &c) { return !c.isZero() && !c.isOne() && !c.isAllOnes(); };
          if (plain(c1) && plain(c2))
            assert(left == expected);
          Raw unfolded = op.raw(op.raw(t.solverTerm(x), t.solverTerm(k1)), t.solverTerm(k2));
          for (const Term &folded : {right, left})
            assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(folded), unfolded))}) ==
                   camada::CheckResult::UNSAT);
        }
      }
  }
  return 0;
}
