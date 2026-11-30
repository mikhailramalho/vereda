// Constant choices, comparisons against them, and bounded mixed choices.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
#include <string>
#include <vector>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  auto bits = (*solver)->mkBVSort(32);
  auto bools = (*solver)->mkBoolSort();
  std::vector<Term> guards;
  auto g = [&](unsigned i) {
    if (guards.size() <= i)
      guards.resize(i + 1);
    if (!guards[i])
      guards[i] = t.symbol("g" + std::to_string(i), bools);
    return guards[i];
  };
  Term one = t.bv(1, 32), zero = t.bv(0, 32);

  auto equivalent = [&](Term folded, Term value, Term constant) {
    auto original = (*solver)->mkEqual(t.solverTerm(value), t.solverTerm(constant));
    auto same = (*solver)->mkEqual(original, t.solverTerm(folded));
    assert((*solver)->checkSatAssuming({(*solver)->mkNot(same)}) ==
           camada::CheckResult::UNSAT);
  };

  Term innerChoice = t.ite(g(1), one, zero);
  equivalent(t.eq(innerChoice, one), innerChoice, one);
  Term mergedChoice = t.ite(g(2), zero, innerChoice);
  equivalent(t.eq(mergedChoice, one), mergedChoice, one);

  Term chain = zero;
  for (unsigned i = 0; i < 32; ++i) {
    Term v = t.bv(i + 2, 32);
    chain = t.ite(g(i), v, chain);
  }
  Term folded = t.eq(chain, t.bv(2, 32));
  assert(!t.constant(folded));
  equivalent(folded, chain, t.bv(2, 32));
  assert(t.eq(t.bv(2, 32), chain) == folded);
  equivalent(t.eq(t.bv(2, 32), chain), chain, t.bv(2, 32));

  // Shared subtrees remain linear to rewrite rather than being expanded
  // once for every path through the DAG.
  Term shared = zero;
  for (unsigned i = 0; i < 10; ++i) {
    Term left = t.ite(g(50 + 3 * i), shared, t.bv(100 + 2 * i, 32));
    Term right = t.ite(g(51 + 3 * i), shared, t.bv(101 + 2 * i, 32));
    shared = t.ite(g(52 + 3 * i), left, right);
  }
  Term sharedEq = t.eq(shared, t.bv(100, 32));
  equivalent(sharedEq, shared, t.bv(100, 32));

  Term small = t.ite(g(32), zero, t.ite(g(33), one, zero));
  Term smallExpected = t.ite(g(32), t.boolean(false), g(33));
  Term smallFold = t.eq(small, one);
  auto smallSame = (*solver)->mkEqual(t.solverTerm(smallFold), t.solverTerm(smallExpected));
  assert((*solver)->checkSatAssuming({(*solver)->mkNot(smallSame)}) ==
         camada::CheckResult::UNSAT);
  equivalent(smallFold, small, one);

  // Chains beyond the bound remain comparisons instead of being expanded.
  Term deep = zero;
  for (unsigned i = 0; i < 33; ++i)
    deep = t.ite(g(i), t.bv(i + 100, 32), deep);
  Term tooDeep = t.eq(deep, zero);
  assert(!t.constant(tooDeep));
  equivalent(tooDeep, deep, zero);

  Term x = t.symbol("x", bits), c = t.bv(7, 32), guard = g(40);
  Term trueArm = t.ite(guard, x, c), falseArm = t.ite(guard, c, x);
  Term trueFold = t.lor(t.lnot(guard), t.eq(x, c));
  Term falseFold = t.lor(guard, t.eq(x, c));
  assert(t.eq(trueArm, c) == trueFold);
  assert(t.eq(c, falseArm) == falseFold);
  equivalent(t.eq(trueArm, c), trueArm, c);
  equivalent(t.eq(c, falseArm), falseArm, c);
  assert(t.lnot(t.eq(trueArm, c)) == t.lnot(trueFold));

  // A large nonconstant arm is left intact rather than duplicated into a
  // Boolean formula at every level of a choice chain.
  Term large = x;
  for (unsigned i = 0; i < 40; ++i)
    large = t.add(large, t.symbol("v" + std::to_string(i), bits));
  Term mixed = t.ite(guard, large, c);
  Term mixedEq = t.eq(mixed, c);
  assert(!t.constant(mixedEq));
  equivalent(mixedEq, mixed, c);

  return 0;
}
