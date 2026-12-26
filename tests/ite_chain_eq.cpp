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

  // Reachability joins collapse reverse-order cascades without changing
  // the represented disjunction, including absorption and complements.
  {
    Term parent = g(1100), branch = g(1101), tail = g(1102);
    Term yes = t.land(parent, branch), no = t.land(parent, t.lnot(branch));
    Term chain = t.lor(tail, yes);
    assert(t.joinGuards(chain, no) == t.lor(tail, parent));
    assert(t.joinGuards(no, chain) == t.lor(tail, parent));
    for (auto [a, b] : std::vector<std::pair<Term, Term>>{
             {chain, no}, {no, chain}, {t.lor(t.lnot(branch), tail), branch},
             {t.lor(parent, tail), t.land(parent, branch)}, {chain, parent}}) {
      for (auto [left, right] : {std::make_pair(a, b), std::make_pair(b, a)}) {
        auto original = (*solver)->mkOr(t.solverTerm(left), t.solverTerm(right));
        auto same = (*solver)->mkEqual(original, t.solverTerm(t.joinGuards(left, right)));
        assert((*solver)->checkSatAssuming({(*solver)->mkNot(same)}) ==
               camada::CheckResult::UNSAT);
      }
    }
  }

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

  // Excluding a complete finite choice is impossible, even with symbolic
  // leaves and shared subtrees. Keep raw solver formulas for the miter so
  // that the test does not repeat the simplification being checked.
  Term yLeaf = t.symbol("yLeaf", bits), zLeaf = t.symbol("zLeaf", bits);
  Term dag = t.ite(g(90), x, yLeaf);
  dag = t.ite(g(91), dag, t.ite(g(92), zLeaf, dag));
  Term missingX = t.lnot(t.eq(dag, x));
  Term missingY = t.lnot(t.eq(yLeaf, dag));
  Term missingZ = t.lnot(t.eq(dag, zLeaf));
  Term incomplete = t.land(missingX, missingY);
  assert(!t.isFalse(incomplete));
  auto rawIncomplete = (*solver)->mkAnd(t.solverTerm(missingX), t.solverTerm(missingY));
  assert((*solver)->checkSatAssuming({rawIncomplete}) == camada::CheckResult::SAT);
  Term complete = t.land(incomplete, missingZ);
  assert(t.isFalse(complete));
  auto rawComplete = (*solver)->mkAnd(rawIncomplete, t.solverTerm(missingZ));
  assert((*solver)->checkSatAssuming({rawComplete}) == camada::CheckResult::UNSAT);
  assert(t.isFalse(t.land(missingZ, incomplete)));
  // A disjunction is not a set of simultaneous exclusions.
  Term alternatives = t.land(t.lor(missingX, missingY), missingZ);
  assert(!t.isFalse(alternatives));
  assert((*solver)->checkSatAssuming({t.solverTerm(alternatives)}) == camada::CheckResult::SAT);
  // Excluding an entire subtree also excludes every value it can return.
  Term subtree = t.ite(g(93), x, yLeaf);
  Term outerChoice = t.ite(g(94), subtree, zLeaf);
  assert(t.isFalse(t.land(t.lnot(t.eq(outerChoice, subtree)),
                         t.lnot(t.eq(outerChoice, zLeaf)))));

  // Leave enough budget for the finite membership folds this bounds.
  std::vector<Term> members;
  for (unsigned i = 0; i < 128; ++i)
    members.push_back(t.symbol("member" + std::to_string(i), bits));
  Term wideChoice = members.front();
  for (unsigned i = 1; i < members.size(); ++i)
    wideChoice = t.ite(g(4000 + i), members[i], wideChoice);
  Term membershipGuard = t.boolean(true);
  for (const Term &member : members)
    membershipGuard = t.land(membershipGuard, t.lnot(t.eq(wideChoice, member)));
  assert(t.isFalse(membershipGuard));

  // Exhausting the guard budget must leave the exact conjunction for the
  // solver, even when the exclusions encountered before exhaustion cover it.
  Term longGuard = incomplete;
  for (unsigned i = 0; i < 1100; ++i)
    longGuard = t.land(longGuard, g(1000 + i));
  Term boundedComplete = t.land(longGuard, missingZ);
  assert(!t.isFalse(boundedComplete));
  assert((*solver)->checkSatAssuming({t.solverTerm(boundedComplete)}) ==
         camada::CheckResult::UNSAT);
  Term boundedReverse = t.land(missingZ, longGuard);
  assert(!t.isFalse(boundedReverse));
  assert((*solver)->checkSatAssuming({t.solverTerm(boundedReverse)}) ==
         camada::CheckResult::UNSAT);

  // The choice DAG shares the same budget. An uncovered leaf beyond the
  // limit must not be mistaken for a completed contradiction proof.
  // Alternate leaves so same-arm merging cannot flatten the deep chain.
  Term deepChoice = dag;
  for (unsigned i = 0; i < 1100; ++i)
    deepChoice = t.ite(g(2200 + i), i % 2 ? x : yLeaf, deepChoice);
  Term deepMissingY = t.lnot(t.eq(deepChoice, yLeaf));
  Term deepMissingZ = t.lnot(t.eq(deepChoice, zLeaf));
  Term deepIncomplete = t.land(deepMissingY, deepMissingZ);
  assert(!t.isFalse(deepIncomplete));
  assert((*solver)->checkSatAssuming({t.solverTerm(deepIncomplete)}) ==
         camada::CheckResult::SAT);
  Term deepComplete = t.land(deepIncomplete, t.lnot(t.eq(deepChoice, x)));
  assert(!t.isFalse(deepComplete));
  assert((*solver)->checkSatAssuming({t.solverTerm(deepComplete)}) ==
         camada::CheckResult::UNSAT);

  // A path's Boolean facts settle the leaves of a Boolean decision, next to
  // the comparisons its bounds settle (#620): y is in [0, 3].
  Term b = g(50), y = t.symbol("y", bits);
  auto upTo3 = [&](const Term &e) -> std::optional<Terms::Bounds> {
    if (e == y)
      return Terms::Bounds{0, 3, 0, 3};
    return std::nullopt;
  };
  auto knows = [&](int v) {
    return [&b, v](const Term &e) { return e == b ? v : -1; };
  };
  auto yes = knows(1), no = knows(0);
  Term below5 = t.ult(y, t.bv(5, 32)), below2 = t.ult(y, t.bv(2, 32));
  assert(t.decide(t.land(b, below5), upTo3) == -1);
  assert(t.decide(t.land(b, below5), upTo3, yes) == 1);
  assert(t.decide(t.land(b, below5), upTo3, no) == 0);
  // Opposite facts on sibling paths, one after the other: nothing is kept.
  assert(t.decide(t.land(b, below5), upTo3, yes) == 1);
  assert(t.decide(t.lor(b, below2), upTo3, yes) == 1);
  assert(t.decide(t.lor(b, below2), upTo3, no) == -1);
  assert(t.decide(t.lor(t.lnot(b), below5), upTo3, no) == 1);
  Term choose = t.ite(b, below5, below2);
  assert(t.decide(choose, upTo3) == -1);
  assert(t.decide(choose, upTo3, yes) == 1);
  assert(t.decide(choose, upTo3, no) == -1);
  assert(t.decide(t.ite(b, below2, below5), upTo3, no) == 1);

  // A read past a store whose index is a chain of choices: the facts on its
  // guards say the indices are equal, so the read is the value stored.
  auto indices = (*solver)->mkBVSort(32);
  Term memory = t.symbol("memory", (*solver)->mkArraySort(indices, bits));
  Term at = t.ite(g(51), t.bv(5, 32), t.ite(g(52), t.bv(7, 32), t.bv(9, 32)));
  Term stored = t.symbol("stored", bits), other = t.symbol("other", bits);
  Term read = t.eq(t.select(t.store(memory, t.bv(5, 32), stored), at), other);
  auto first = [&](const Term &e) { return e == g(51) ? 1 : -1; };
  assert(t.assuming(read, upTo3, 256, first) == t.eq(stored, other));

  // extractConst looks through a choice nested inside a concat inside a choice.
  {
    Term obj = t.bv(7, 16);
    Term off1 = t.symbol("off1", (*solver)->mkBVSort(16));
    Term off2 = t.symbol("off2", (*solver)->mkBVSort(16));
    Term off3 = t.symbol("off3", (*solver)->mkBVSort(16));
    Term innerPtr = t.ite(g(60), t.concat(obj, off1), t.concat(obj, off2));
    Term wrapped = t.concat(innerPtr, t.bv(0, 8));
    Term outerPtr = t.ite(g(61), wrapped, t.concat(t.concat(obj, off3), t.bv(0, 8)));
    assert(t.extract(outerPtr, 39, 24) == obj);
  }

  // Check both arm orientations and masks spanning machine words. A single
  // different bit or symbolic leaf must survive, even at the end of a chain.
  auto sameBits = [&](Term folded, const camada::SMTExprRef &raw) {
    auto same = (*solver)->mkEqual(t.solverTerm(folded), raw);
    assert((*solver)->checkSatAssuming({(*solver)->mkNot(same)}) ==
           camada::CheckResult::UNSAT);
  };
  for (unsigned w : {8u, 32u, 64u, 65u, 96u, 129u}) {
    using llvm::APInt;
    APInt bits = APInt::getSignMask(w) | APInt(w, 1);
    Term mask = t.bv(bits);
    unsigned lo = w - 3;
    auto check = [&](Term value, bool fixed) {
      auto raw = t.solverTerm(value);
      Term field = t.extract(value, w - 1, lo);
      assert(bool(t.constant(field)) == fixed);
      sameBits(field, (*solver)->mkBVExtract(w - 1, lo, raw));
      for (Term masked : {t.bvand(value, mask), t.bvand(mask, value)}) {
        assert(bool(t.constant(masked)) == fixed);
        sameBits(masked, (*solver)->mkBVAnd(raw, t.solverTerm(mask)));
      }
    };
    Term symbol = t.symbol("leaf" + std::to_string(w), (*solver)->mkBVSort(w));
    auto exits = [&](Term tail) {
      for (unsigned i = 1; i <= 12; ++i) {
        Term v = t.bv(bits | APInt(w, 2 * i));
        tail = i % 2 ? t.ite(g(i), v, tail) : t.ite(g(i), tail, v);
      }
      return tail;
    };
    Term fixed = exits(mask);
    check(fixed, true);
    check(exits(t.bv(1, w)), false);
    check(exits(symbol), false);
    check(t.ite(g(20), fixed, exits(symbol)), false);
    Term changed = t.ite(g(22), t.bv(1, w), fixed);
    check(t.ite(g(23), changed, mask), false);
    assert(t.bvand(fixed, t.bv(1, w)) == t.bv(1, w));

    // A concat inside another choice exercises the extractConst predictor.
    Term packed = t.ite(g(21), t.concat(fixed, one), t.concat(mask, zero));
    assert(t.extract(packed, w + 31, lo + 32) == t.bv(4, 3));
  }

  // Bits every arm shares are known however long the chain is.
  Term odds = one;
  for (unsigned i = 1; i <= 513; ++i) {
    odds = t.ite(g(i), t.bv(8 * i + 1, 32), odds);
    if (i >= 512) {
      Term low = t.extract(odds, 0, 0), mask = t.bv(5, 32);
      Term masked = t.bvand(odds, mask);
      assert(t.constant(low));
      assert(t.constant(masked));
      sameBits(low, (*solver)->mkBVExtract(0, 0, t.solverTerm(odds)));
      sameBits(masked, (*solver)->mkBVAnd(t.solverTerm(odds), t.solverTerm(mask)));
    }
  }

  // Deep sub, extract, ite, lor, and eq-concat chains must not overflow the stack.
  {
    constexpr unsigned Depth = 200000;
    Term s1 = t.symbol("s1", bits), s2 = t.symbol("s2", bits);
    Term lhs = s1, rhs = s2;
    for (unsigned i = 0; i < Depth; ++i) {
      Term k = t.symbol("k" + std::to_string(i), bits);
      lhs = t.add(k, lhs);
      rhs = t.add(k, rhs);
    }
    assert(t.sub(lhs, rhs) == t.sub(s1, s2));

    // A symbol at the bottom prevents concat from folding to one constant.
    Term narrow = t.symbol("narrow_sym", (*solver)->mkBVSort(8));
    Term wide = narrow;
    for (unsigned i = 0; i < 20000; ++i)
      wide = t.concat(t.bv(i & 1, 1), wide);
    assert(t.extract(wide, 7, 0) == narrow);

    // Arm-merging in ite shares the false arm of the nested ite.
    Term inner = t.ite(g(63), t.bv(1, 32), t.bv(0, 32));
    Term merged = t.ite(g(62), t.bv(0, 32), inner);
    assert(merged == t.ite(t.land(t.lnot(g(62)), g(63)), t.bv(1, 32), t.bv(0, 32)));

    // Deep lor over shared-prefix conjunctions caps cleanly and stays equivalent.
    Term a1 = t.symbol("a1", bools), a2 = t.symbol("a2", bools);
    for (unsigned i = 0; i < 200; ++i) {
      Term p = t.symbol("p" + std::to_string(i), bools);
      a1 = t.land(p, a1);
      a2 = t.land(p, a2);
    }
    Term dis = t.lor(a1, a2);
    auto origOr = (*solver)->mkOr(t.solverTerm(a1), t.solverTerm(a2));
    assert((*solver)->checkSatAssuming(
               {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(dis), origOr))}) ==
           camada::CheckResult::UNSAT);

    // Deep eq against a concat chain caps cleanly and stays equivalent.
    Term catEq = t.symbol("cat_leaf", (*solver)->mkBVSort(8));
    for (unsigned i = 0; i < 200; ++i)
      catEq = t.concat(t.symbol("cb" + std::to_string(i), (*solver)->mkBVSort(1)), catEq);
    Term zeroCat = t.bv(0, catEq.width());
    Term eqCat = t.eq(catEq, zeroCat);
    auto origEq = (*solver)->mkEqual(t.solverTerm(catEq), t.solverTerm(zeroCat));
    assert((*solver)->checkSatAssuming(
               {(*solver)->mkNot((*solver)->mkEqual(t.solverTerm(eqCat), origEq))}) ==
           camada::CheckResult::UNSAT);
  }

  return 0;
}
