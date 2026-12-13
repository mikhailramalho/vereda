// Shifts by constants: by the width or more, shl and lshr give 0 and ashr
// shifts by width - 1 (SMT-LIB); (x op c1) op c2 is x op (c1 + c2) for the
// same shift, 0 (or width - 1 for ashr) where the sum reaches the width.
// Every chain stays equal to the unfolded term for every x (#708).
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
      {[&](const Term &a, const Term &b) { return t.shl(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVShl(a, b); }},
      {[&](const Term &a, const Term &b) { return t.lshr(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVLshr(a, b); }},
      {[&](const Term &a, const Term &b) { return t.ashr(a, b); },
       [&](const Raw &a, const Raw &b) { return s.mkBVAshr(a, b); }},
  };
  for (unsigned w : {1u, 8u, 64u}) {
    Term x = t.symbol("x" + std::to_string(w), s.mkBVSort(w));
    std::vector<llvm::APInt> amounts;
    std::initializer_list<uint64_t> values = {0, 1, 2, w - 1, w, w + 1};
    for (uint64_t v : values)
      amounts.push_back(llvm::APInt(64, v).zextOrTrunc(w));
    amounts.push_back(llvm::APInt::getAllOnes(w));
    for (const Case &op : cases)
      for (const llvm::APInt &c1 : amounts)
        for (const llvm::APInt &c2 : amounts) {
          Term k1 = t.bv(c1), k2 = t.bv(c2);
          Term folded = op.build(op.build(x, k1), k2);
          Raw unfolded = op.raw(op.raw(t.solverTerm(x), t.solverTerm(k1)), t.solverTerm(k2));
          assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(folded), unfolded))}) ==
                 camada::CheckResult::UNSAT);
        }
  }
  Term x = t.symbol("x", s.mkBVSort(8));
  auto k = [&](uint64_t v) { return t.bv(v, 8); };
  assert(t.shl(t.shl(x, k(3)), k(2)) == t.shl(x, k(5)));
  assert(t.shl(t.shl(x, k(5)), k(4)) == k(0));
  assert(t.shl(x, k(8)) == k(0));
  assert(t.shl(x, k(200)) == k(0));
  assert(t.lshr(t.lshr(x, k(3)), k(2)) == t.lshr(x, k(5)));
  assert(t.lshr(t.lshr(x, k(5)), k(4)) == k(0));
  assert(t.lshr(x, k(8)) == k(0));
  assert(t.ashr(t.ashr(x, k(3)), k(2)) == t.ashr(x, k(5)));
  assert(t.ashr(t.ashr(x, k(5)), k(4)) == t.ashr(x, k(7)));
  assert(t.ashr(x, k(8)) == t.ashr(x, k(7)));
  assert(t.ashr(x, k(200)) == t.ashr(x, k(7)));
  // A 1-bit value: a shift by 1 or more is 0, or the value itself for ashr.
  Term b = t.symbol("b", s.mkBVSort(1));
  assert(t.shl(b, t.bv(1, 1)) == t.bv(0, 1));
  assert(t.ashr(b, t.bv(1, 1)) == b);
  // Every byte of an aligned word must have the same element index.
  // Compare with raw SMT shifts, including modular address wrap and the
  // first displacement that carries into the next element.
  for (unsigned w : {8u, 32u, 64u}) {
    Term address = t.symbol("address" + std::to_string(w), s.mkBVSort(w));
    for (unsigned shift : {1u, 2u, 3u}) {
      Term scale = t.bv(1u << shift, w), amount = t.bv(shift, w);
      Term aligned = t.mul(address, scale);
      Term index = t.zext(t.extract(address, w - shift - 1, 0), shift);
      assert(t.lshr(aligned, amount) == index);
      for (unsigned offset = 0; offset <= (1u << shift); ++offset) {
        Term displaced = t.add(aligned, t.bv(offset, w));
        Term folded = t.lshr(displaced, amount);
        auto raw = s.mkBVLshr(s.mkBVAdd(s.mkBVMul(t.solverTerm(address), t.solverTerm(scale)),
                                       t.solverTerm(t.bv(offset, w))), t.solverTerm(amount));
        assert(s.checkSatAssuming({s.mkNot(s.mkEqual(t.solverTerm(folded), raw))}) ==
               camada::CheckResult::UNSAT);
        if (offset < (1u << shift))
          assert(folded == index);
        auto lowMask = llvm::APInt::getLowBitsSet(w, shift);
        assert(t.extract(displaced, shift - 1, 0) ==
               t.bv((llvm::APInt(w, offset) & lowMask).trunc(shift)));
        Term backwards = t.sub(aligned, t.bv(offset, w));
        assert(t.extract(backwards, shift - 1, 0) ==
               t.bv((-llvm::APInt(w, offset)).trunc(shift)));
      }
    }
  }
  return 0;
}
