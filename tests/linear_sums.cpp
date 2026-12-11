// Linear-sum normalisation in Terms::add and Terms::sub merges equal or
// opposite symbolic summands, cancels them cleanly, and preserves bitvector
// semantics across widths.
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

  Term x = t.symbol("x", bv32), y = t.symbol("y", bv32);

  // Coefficient merging across add/sub/mul/shl.
  Term threeX = t.mul(x, t.bv(3, 32));
  assert(t.add(x, t.mul(x, t.bv(2, 32))) == threeX);
  assert(t.add(t.add(x, x), x) == threeX);
  assert(t.sub(t.mul(x, t.bv(2, 32)), x) == x);
  assert(t.add(x, x) == t.shl(x, t.bv(1, 32)));
  assert(t.add(t.shl(x, t.bv(1, 32)), x) == threeX);
  assert(t.sub(t.shl(x, t.bv(2, 32)), t.mul(x, t.bv(4, 32))) == t.bv(0, 32));
  assert(t.isTrue(t.eq(t.shl(x, t.bv(1, 32)), t.mul(x, t.bv(2, 32)))));
  assert(t.isTrue(t.eq(t.mul(t.bv(8, 32), x), t.shl(x, t.bv(3, 32)))));
  assert(t.isTrue(t.eq(t.add(x, x), t.mul(x, t.bv(2, 32)))));
  assert(!t.isTrue(t.eq(t.shl(x, t.bv(1, 32)), t.mul(x, t.bv(4, 32)))));
  assert(!t.isTrue(t.eq(t.shl(x, t.bv(1, 32)), t.mul(y, t.bv(2, 32)))));
  assert(t.shl(x, t.bv(32, 32)) == t.bv(0, 32));

  // Negation, bitwise all-ones, and constant-offset equalities.
  Term allOnes = t.bv(llvm::APInt::getAllOnes(32));
  assert(t.isTrue(t.eq(t.sub(t.bv(0, 32), x), t.mul(x, allOnes))));
  assert(t.isTrue(t.eq(t.mul(allOnes, x), t.sub(t.bv(0, 32), x))));
  assert(!t.isTrue(t.eq(t.sub(t.bv(0, 32), x), t.mul(y, allOnes))));
  assert(t.bvor(x, allOnes) == allOnes);
  assert(t.bvor(allOnes, x) == allOnes);
  assert(t.bvxor(x, allOnes) == t.bvnot(x));
  assert(t.bvxor(allOnes, x) == t.bvnot(x));
  assert(t.isTrue(t.eq(t.bvxor(x, allOnes), t.bvnot(x))));
  assert(t.isTrue(t.eq(t.add(x, t.bv(-5, 32)), t.sub(x, t.bv(5, 32)))));
  assert(t.isFalse(t.eq(t.add(x, t.bv(3, 32)), t.add(x, t.bv(5, 32)))));
  assert(t.isFalse(t.eq(t.add(x, t.bv(3, 32)), x)));
  assert(t.isFalse(t.eq(t.sub(x, t.bv(3, 32)), x)));
  assert(t.isFalse(t.eq(t.sub(t.bv(3, 32), x), t.sub(t.bv(5, 32), x))));

  // Constant left shifts stay Op::Shl (non-arithmetic), while Op::Mul stays arithmetic
  // so Memory::ite's flush heuristic on pointer-stride multiplications is preserved.
  assert(!t.arithmetic(t.shl(x, t.bv(3, 32))));
  assert(!t.arithmetic(t.add(x, x)));
  assert(t.arithmetic(t.mul(x, t.bv(8, 32))));
  assert(t.arithmetic(threeX));

  // A joined value can appear both in a shared partial sum and on its own.
  Term cond = t.symbol("cond", (*solver)->mkBoolSort());
  Term joined = t.ite(cond, x, y);
  Term partial = t.add(joined, x);
  Term sum = t.add(partial, joined);
  Term left, right;
  assert(t.isAdd(sum, left, right));
  assert((left == partial && right == joined) || (left == joined && right == partial));
  Term expanded = t.add(t.shl(joined, t.bv(1, 32)), x);
  auto different = (*solver)->mkNot((*solver)->mkEqual(t.solverTerm(sum), t.solverTerm(expanded)));
  assert((*solver)->checkSatAssuming({different}) == camada::CheckResult::UNSAT);

  // Opposite symbolic terms cancel through nested sums.
  assert(t.add(t.sub(y, x), x) == y);
  assert(t.sub(t.add(t.add(x, y), t.bv(5, 32)), t.add(x, t.bv(5, 32))) == y);

  // Cancel a common base through both arms, preserving the choice for every
  // condition and every base (including modular wraparound).
  for (unsigned w : {1u, 8u, 32u, 64u}) {
    auto sort = (*solver)->mkBVSort(w);
    Term base = t.symbol("base" + std::to_string(w), sort);
    Term other = t.symbol("other" + std::to_string(w), sort);
    Term c8 = t.bv(llvm::APInt(64, 8).trunc(w)), c12 = t.bv(llvm::APInt(64, 12).trunc(w));
    Term arms = t.ite(cond, t.add(base, c8), t.add(base, c12));
    Term offset = t.sub(arms, base);
    assert(offset == t.ite(cond, c8, c12));
    auto raw = (*solver)->mkBVSub(t.solverTerm(arms), t.solverTerm(base));
    assert((*solver)->checkSatAssuming(
               {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(offset), raw))}) ==
           camada::CheckResult::UNSAT);
    // One arm equal to the base gives zero; nested choices cancel recursively.
    assert(t.sub(t.ite(cond, base, t.add(base, c12)), base) ==
           t.ite(cond, t.bv(0, w), c12));
    Term inner = t.ite(t.eq(other, c8), base, t.add(base, c12));
    assert(t.sub(t.ite(cond, t.add(base, c8), inner), base) ==
           t.ite(cond, c8, t.ite(t.eq(other, c8), t.bv(0, w), c12)));
    // Failure on either arm must retain the complete subtraction.
    for (Term partial : {t.ite(cond, t.add(base, c8), other),
                         t.ite(cond, other, t.add(base, c12))}) {
      Term result = t.sub(partial, base);
      auto expected = (*solver)->mkBVSub(t.solverTerm(partial), t.solverTerm(base));
      assert((*solver)->checkSatAssuming(
                 {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(result), expected))}) ==
             camada::CheckResult::UNSAT);
    }
  }

  // 2 * (x + 75) - (x + 100) - (x - 50) == 100.
  Term expr = t.sub(t.sub(t.mul(t.add(x, t.bv(75, 32)), t.bv(2, 32)),
                          t.add(x, t.bv(100, 32))),
                    t.sub(x, t.bv(50, 32)));
  assert(expr == t.bv(100, 32));

  // Products of symbols merge in either factor order, with deterministic rank order.
  Term xy = t.mul(x, y), yx = t.mul(y, x);
  assert(t.sub(xy, yx) == t.bv(0, 32));
  assert(t.add(xy, t.add(yx, xy)) == t.mul(xy, t.bv(3, 32)));
  assert(t.add(yx, t.add(xy, yx)) == t.mul(xy, t.bv(3, 32)));

  // Subtraction where lhs is not a sum and rhs is a sum.
  Term subRhsSum = t.sub(x, t.sub(y, x));
  assert(subRhsSum == t.sub(t.add(x, x), y));
  Term subRhsAdd = t.sub(x, t.add(y, t.mul(x, t.bv(2, 32))));
  assert(subRhsAdd == t.sub(t.sub(t.bv(0, 32), x), y));

  // Past the 16-operand expansion bound, add falls back to the unmerged node
  // without overflowing or mis-folding.
  Term s0 = t.symbol("s0", bv32);
  Term longSum = s0;
  for (unsigned i = 1; i <= 18; ++i)
    longSum = t.add(longSum, t.symbol("s" + std::to_string(i), bv32));
  Term pastBound = t.add(longSum, s0);
  Term a, b;
  assert(t.isAdd(pastBound, a, b) && a == longSum && b == s0);

  // Verify semantics with Bitwuzla across widths, including min signed coeff.
  for (unsigned w : {1u, 8u, 32u, 64u}) {
    auto sort = (*solver)->mkBVSort(w);
    Term a = t.symbol("a" + std::to_string(w), sort);
    Term b = t.symbol("b" + std::to_string(w), sort);
    llvm::APInt minS = llvm::APInt::getSignedMinValue(w);
    Term lhs = t.add(t.add(t.mul(a, t.bv(minS)), b), t.sub(t.bv(0, w), b));
    auto raw = (*solver)->mkBVMul(t.solverTerm(a), t.solverTerm(t.bv(minS)));
    assert((*solver)->checkSatAssuming(
               {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(lhs), raw))}) ==
           camada::CheckResult::UNSAT);
    Term negA = t.mul(a, t.bv(llvm::APInt::getAllOnes(w)));
    auto rawNeg = (*solver)->mkBVMul(t.solverTerm(a), t.solverTerm(t.bv(llvm::APInt::getAllOnes(w))));
    assert((*solver)->checkSatAssuming(
               {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(negA), rawNeg))}) ==
           camada::CheckResult::UNSAT);
    if (w > 1) {
      Term shl1 = t.shl(a, t.bv(1, w));
      auto rawShl = (*solver)->mkBVShl(t.solverTerm(a), t.solverTerm(t.bv(1, w)));
      assert((*solver)->checkSatAssuming(
                 {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(shl1), rawShl))}) ==
             camada::CheckResult::UNSAT);
    }
  }
  return 0;
}
