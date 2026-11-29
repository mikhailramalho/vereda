// Normal forms for commutative operations (#535): equal sums, products,
// masks and comparisons written in another order or grouping are one term,
// so the solver never has to prove the operation commutative.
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
  auto word = (*solver)->mkBVSort(32);
  Term x = t.symbol("x", word), y = t.symbol("y", word), z = t.symbol("z", word);
  Term three = t.bv(3, 32);

  // (3x)y, x(3y), (yx)3 and 3(xy) are one product.
  Term p = t.mul(t.mul(three, x), y);
  assert(p == t.mul(x, t.mul(three, y)));
  assert(p == t.mul(t.mul(y, x), three));
  assert(p == t.mul(three, t.mul(x, y)));
  // Constants fold across the chain: (2x)(3y) is 6xy.
  assert(t.mul(t.mul(t.bv(2, 32), x), t.mul(three, y)) == t.mul(t.mul(x, y), t.bv(6, 32)));
  // Sums alike, and x - 5 is x + (-5).
  Term s = t.add(t.add(x, t.bv(1, 32)), t.add(z, y));
  assert(s == t.add(t.add(y, t.add(t.bv(1, 32), z)), x));
  assert(t.sub(x, t.bv(5, 32)) == t.add(t.bv(-5, 32), x));
  assert(t.sub(t.add(x, t.bv(7, 32)), t.bv(7, 32)) == x);
  // Cancelling constants disappear even when more than one variable remains.
  Term cancelA = t.symbol("cancel_a", word), cancelB = t.symbol("cancel_b", word);
  Term cancelled = t.add(t.add(cancelA, three), t.sub(cancelB, three));
  auto plainSum = (*solver)->mkBVAdd(t.solverTerm(cancelA), t.solverTerm(cancelB));
  assert(*t.solverTerm(cancelled) == *plainSum);
  assert(cancelled == t.add(cancelA, cancelB));
  assert(t.sub(t.add(t.add(cancelA, cancelB), three), three) == t.add(cancelA, cancelB));
  // Sums are linear forms: x + 2x is 3x, y - x + x is y, (x + y) - (y + x)
  // is 0, and a constant times a sum distributes.
  assert(t.add(x, t.mul(x, t.bv(2, 32))) == t.mul(x, three));
  assert(t.add(t.sub(y, x), x) == y);
  assert(t.sub(t.add(x, y), t.add(y, x)) == t.bv(0, 32));
  assert(t.mul(t.add(x, y), three) == t.add(t.mul(three, y), t.mul(x, three)));
  // The signed-accumulator summary and its differently grouped assertion
  // must still agree without asking the solver to multiply (#535).
  assert(t.add(t.bv(-7, 32), t.mul(x, t.mul(t.bv(-3, 32), y))) ==
         t.sub(t.bv(-7, 32), t.mul(t.mul(three, x), y)));
  // Shifts by constants are products and quotients; constant divisions merge.
  assert(t.shl(x, t.bv(2, 32)) == t.mul(x, t.bv(4, 32)));
  assert(t.lshr(x, t.bv(3, 32)) == t.udiv(x, t.bv(8, 32)));
  assert(t.udiv(t.udiv(x, three), t.bv(5, 32)) == t.udiv(x, t.bv(15, 32)));
  assert(t.udiv(t.udiv(x, t.bv(0x10000, 32)), t.bv(0x10000, 32)) == t.bv(0, 32));
  assert(t.sdiv(t.sdiv(x, three), t.bv(5, 32)) == t.sdiv(x, t.bv(15, 32)));
  assert(t.sdiv(t.sdiv(x, t.bv(-1, 32)), t.bv(2, 32)) != t.sdiv(x, t.bv(-2, 32)));
  assert(t.urem(t.urem(x, t.bv(12, 32)), t.bv(4, 32)) == t.urem(x, t.bv(4, 32)));
  assert(t.srem(t.srem(x, t.bv(12, 32)), t.bv(4, 32)) == t.srem(x, t.bv(4, 32)));
  // Memory joins must classify the emitted operation, so normalization of
  // a negation or shift does not move its object into SMT arrays.
  assert(!t.arithmetic(t.sub(x, y)));
  assert(!t.arithmetic(t.mul(x, t.bv(-1, 32))));
  assert(!t.arithmetic(t.shl(x, t.bv(2, 32))));
  assert(!t.arithmetic(t.lshr(x, t.bv(2, 32))));
  assert(!t.arithmetic(t.udiv(x, t.bv(1, 32))));
  assert(t.arithmetic(t.mul(x, y)));
  assert(t.arithmetic(t.mul(x, three)));
  assert(t.arithmetic(t.udiv(x, three)));
  assert(t.arithmetic(t.mul(t.mul(x, y), t.bv(-1, 32))));
  assert(t.arithmetic(t.shl(t.mul(x, y), t.bv(2, 32))));
  assert(t.arithmetic(t.lshr(t.mul(x, y), t.bv(2, 32))));
  // A normalized right shift retains both global and path-local ranges.
  Term byte = t.zext(t.symbol("shift_byte", (*solver)->mkBVSort(8)), 24);
  Term quarter = t.lshr(byte, t.bv(2, 32));
  auto range = t.range(quarter);
  assert(range && range->lo == 0 && range->hi == 63 && range->stride == 1);
  assert(t.isTrue(t.ule(quarter, t.bv(63, 32))));
  range = t.range(t.lshr(t.shl(byte, t.bv(2, 32)), t.bv(1, 32)));
  assert(range && range->lo == 0 && range->hi == 510 && range->stride == 2);
  Term pathShift = t.lshr(x, t.bv(2, 32));
  auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
    return v == x ? std::optional(Terms::Bounds{8, 20, 8, 20}) : std::nullopt;
  };
  range = t.range(pathShift, known);
  assert(range && range->lo == 2 && range->hi == 5);
  assert(!t.range(pathShift));
  Term differenceByte = t.zext(t.symbol("difference_byte", (*solver)->mkBVSort(8)), 24);
  range = t.range(t.sub(t.add(byte, t.bv(256, 32)), differenceByte));
  assert(range && range->lo == 1 && range->hi == 511);
  // Products of sums still need their constant last for cheap lowering
  // and exact division cancellation, even when the caller puts it first.
  Term smallSum = t.add(byte, t.zext(t.symbol("other_shift_byte", (*solver)->mkBVSort(8)), 24));
  Term scaledSum = t.mul(t.bv(4, 32), smallSum);
  assert(t.solverTerm(scaledSum)->getKind() == camada::SMTExprKind::BVShl);
  assert(!t.arithmetic(scaledSum));
  assert(t.udiv(scaledSum, t.bv(4, 32)) == smallSum);
  Term negatedSum = t.mul(t.bv(-1, 32), smallSum);
  assert(t.solverTerm(negatedSum)->getKind() == camada::SMTExprKind::BVNeg);
  assert(!t.arithmetic(negatedSum));
  // Masks: and and or drop repeats, xor drops pairs.
  assert(t.bvand(x, t.bvand(y, x)) == t.bvand(y, x));
  assert(t.bvor(t.bvor(x, y), t.bvor(y, z)) == t.bvor(z, t.bvor(x, y)));
  assert(t.bvxor(x, t.bvxor(y, x)) == y);
  assert(t.bvand(t.bvand(x, t.bv(0xF0, 32)), t.bv(0x3C, 32)) == t.bvand(t.bv(0x30, 32), x));
  // Comparisons and overflow checks of two operands, in one order.
  assert(t.eq(x, y) == t.eq(y, x));
  assert(t.eq(three, x) == t.eq(x, three));
  assert(t.uaddo(x, y) == t.uaddo(y, x));
  assert(t.smulo(p, z) == t.smulo(z, p));
  // A negated condition swaps the arms.
  Term c = t.ult(x, y);
  assert(t.ite(t.lnot(c), x, z) == t.ite(c, z, x));

  // A canonical key must share equivalent terms without redrawing the
  // first sum, comparison or conditional sent to the solver (#536).
  Term u = t.symbol("first_u", word), v = t.symbol("first_v", word);
  Term w = t.symbol("first_w", word);
  auto sumShape = (*solver)->mkBVAdd(
      t.solverTerm(u), (*solver)->mkBVAdd(t.solverTerm(v), t.solverTerm(w)));
  Term firstSum = t.add(u, t.add(v, w));
  assert(*t.solverTerm(firstSum) == *sumShape);
  assert(firstSum == t.add(t.add(w, u), v));
  auto offsetShape = (*solver)->mkBVAdd(
      (*solver)->mkBVAdd((*solver)->mkBVAdd(t.solverTerm(u), t.solverTerm(t.bv(1, 32))),
                         t.solverTerm(v)),
      t.solverTerm(t.bv(2, 32)));
  Term firstOffset = t.add(t.add(t.add(u, t.bv(1, 32)), v), t.bv(2, 32));
  assert(*t.solverTerm(firstOffset) == *offsetShape);
  assert(firstOffset == t.add(t.add(v, u), t.bv(3, 32)));
  Term base = t.symbol("layout_base", word);
  Term address = t.add(t.add(base, u), t.bv(7, 32));
  Term offset = t.sub(address, base);
  auto compactOffset = (*solver)->mkBVAdd(t.solverTerm(u), t.solverTerm(t.bv(7, 32)));
  assert(*t.solverTerm(offset) == *compactOffset);
  auto comparisonShape = (*solver)->mkEqual(t.solverTerm(v), t.solverTerm(u));
  Term firstComparison = t.eq(v, u);
  assert(*t.solverTerm(firstComparison) == *comparisonShape);
  assert(firstComparison == t.eq(u, v));
  Term condition = t.symbol("first_condition", (*solver)->mkBoolSort());
  Term negated = t.lnot(condition);
  auto conditionalShape = (*solver)->mkIte(t.solverTerm(negated), t.solverTerm(v), t.solverTerm(w));
  Term firstConditional = t.ite(negated, v, w);
  assert(*t.solverTerm(firstConditional) == *conditionalShape);
  assert(firstConditional == t.ite(condition, w, v));

  // Linear forms still lower a + (-b) to one solver subtraction, with
  // either operand first in rank order (#536).
  for (unsigned bits : {1u, 8u, 32u, 64u}) {
    auto sort = (*solver)->mkBVSort(bits);
    Term left = t.symbol("left" + std::to_string(bits), sort);
    Term right = t.symbol("right" + std::to_string(bits), sort);
    for (auto [a, b] : {std::pair{left, right}, std::pair{right, left}}) {
      Term difference = t.sub(a, b);
      assert(difference == t.add(a, t.mul(b, t.bv(-1, bits))));
      auto actual = t.solverTerm(difference);
      if (bits > 1)
        assert(actual->getKind() == camada::SMTExprKind::BVSub);
      auto expected = (*solver)->mkBVSub(t.solverTerm(a), t.solverTerm(b));
      assert((*solver)->checkSatAssuming({(*solver)->mkNot((*solver)->mkEqual(actual, expected))}) ==
             camada::CheckResult::UNSAT);
    }
    Term negativeSum = t.add(t.sub(t.bv(0, bits), left), t.sub(t.bv(0, bits), right));
    auto expected = (*solver)->mkBVNeg((*solver)->mkBVAdd(t.solverTerm(left), t.solverTerm(right)));
    assert((*solver)->checkSatAssuming(
               {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(negativeSum), expected))}) ==
           camada::CheckResult::UNSAT);
    // The minimum signed coefficient is its own negation modulo 2^bits.
    Term minimum = t.bv(llvm::APInt::getSignedMinValue(bits));
    assert(t.mul(t.sub(left, right), minimum) ==
           t.sub(t.mul(left, minimum), t.mul(right, minimum)));
    auto expectedMinimum = (*solver)->mkBVMul(
        (*solver)->mkBVSub(t.solverTerm(left), t.solverTerm(right)), t.solverTerm(minimum));
    assert((*solver)->checkSatAssuming({(*solver)->mkNot((*solver)->mkEqual(
               t.solverTerm(t.mul(t.sub(left, right), minimum)), expectedMinimum))}) ==
           camada::CheckResult::UNSAT);
  }
  return 0;
}
