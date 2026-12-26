// Boolean path facts fold leaves and compound expressions without leaking
// into sibling paths, joins or the term builder's global caches.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/DataLayout.h>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

using vereda::encode::Encoder;
using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  llvm::DataLayout dl("e-p:64:64");
  vereda::memory::Memory mem(t, dl);
  Encoder enc(t, mem);
  auto boolean = (*solver)->mkBoolSort();
  Term p = t.symbol("p", boolean), q = t.symbol("q", boolean), r = t.symbol("r", boolean);
  // Direct absorption is global, in either operand order. Compare with raw
  // solver connectives so that the equivalence check cannot use the fold.
  for (Term a : {p, t.lnot(p)}) {
    for (Term b : {q, t.lnot(q)}) {
      for (bool reverseOr : {false, true}) {
        Term either = reverseOr ? t.lor(b, a) : t.lor(a, b);
        for (bool reverseAnd : {false, true}) {
          Term folded = reverseAnd ? t.land(a, either) : t.land(either, a);
          assert(folded == a);
          auto rawOr = (*solver)->mkOr(t.solverTerm(a), t.solverTerm(b));
          auto rawAnd = (*solver)->mkAnd(rawOr, t.solverTerm(a));
          assert((*solver)->checkSatAssuming({(*solver)->mkNot(
                     (*solver)->mkEqual(rawAnd, t.solverTerm(folded)))}) ==
                 camada::CheckResult::UNSAT);
        }
      }
    }
  }
  assert(!t.isFalse(t.land(t.lor(p, q), t.lnot(p))));
  assert(!t.isTrue(t.land(t.lor(p, q), r)));
  auto equivalent = [&](const camada::SMTExprRef &raw, Term folded) {
    return (*solver)->checkSatAssuming({(*solver)->mkNot(
               (*solver)->mkEqual(raw, t.solverTerm(folded)))}) == camada::CheckResult::UNSAT;
  };
  // In all four positions the repeated leaf becomes the default.
  for (bool outer : {false, true})
    for (bool inner : {false, true}) {
      Term x = t.bv(1, 8), y = t.bv(2, 8);
      Term arm = t.ite(q, inner ? x : y, inner ? y : x);
      Term folded = t.ite(p, outer ? arm : y, outer ? y : arm);
      Term guard, yes, no;
      assert(t.split(folded, guard, yes, no));
      auto raw = (*solver)->mkIte(t.solverTerm(p), t.solverTerm(outer ? arm : y),
                                  t.solverTerm(outer ? y : arm));
      assert(equivalent(raw, folded));
    }
  // Rebuilding the same guard must preserve both its value and order.
  // A different literal on the same spine must still see contradictions.
  {
    Term prefix = t.land(p, t.lnot(q));
    Term guard = t.land(prefix, r);
    assert(t.land(prefix, r) == guard);
    assert(equivalent((*solver)->mkAnd(t.solverTerm(prefix), t.solverTerm(r)), guard));
    assert(t.land(prefix, p) == prefix);
    assert(t.isFalse(t.land(prefix, q)));
    assert(t.isFalse(t.land(guard, t.lnot(r))));

    // Visiting guard spends the only node. The prefix is already memoized,
    // but r must wait until a later query with budget to spare.
    Terms::Assumed memo;
    auto truth = [&](Term x) { return x == prefix ? 1 : x == r ? 0 : -1; };
    assert(t.isTrue(t.assuming(prefix, {}, 2, truth, &memo)));
    assert(t.assuming(guard, {}, 1, truth, &memo) == r);
    assert(t.isFalse(t.assuming(guard, {}, 4, truth, &memo)));
    assert(t.assuming(guard, {}) == guard);
  }
  // Both operands use the same cached shape. Apply the path's bounds to
  // each use and forget those bounds on the next path.
  {
    Term x = t.symbol("shape_input", (*solver)->mkBVSort(8));
    Term shared = t.add(x, t.bv(1, 8));
    Term pair = t.concat(shared, shared);
    for (unsigned value : {3u, 7u}) {
      auto known = [&](Term e) -> std::optional<Terms::Bounds> {
        if (e == x) return Terms::Bounds{value, value, value, value};
        return std::nullopt;
      };
      auto range = t.range(pair, known);
      assert(range && range->lo == (value + 1) * 257 && range->hi == range->lo);
    }
  }
  // Absorption by either conjunct: a or (b and a) is a, in every order.
  for (Term a : {p, t.lnot(p)}) {
    for (Term b : {q, t.lnot(q)}) {
      for (bool reverseAnd : {false, true}) {
        Term both = reverseAnd ? t.land(b, a) : t.land(a, b);
        for (bool reverseOr : {false, true}) {
          Term folded = reverseOr ? t.lor(both, a) : t.lor(a, both);
          assert(folded == a);
          auto rawAnd = (*solver)->mkAnd(t.solverTerm(b), t.solverTerm(a));
          assert(equivalent((*solver)->mkOr(t.solverTerm(a), rawAnd), folded));
        }
      }
    }
  }
  // Complement reduction: a and (not a or b) is a and b, and a or (not a and
  // b) is a or b, with a keeping its side.
  for (Term a : {p, t.lnot(p)}) {
    for (Term b : {q, t.lnot(q)}) {
      auto rawA = t.solverTerm(a), rawB = t.solverTerm(b);
      for (bool reverseInner : {false, true}) {
        Term either = reverseInner ? t.lor(b, t.lnot(a)) : t.lor(t.lnot(a), b);
        Term both = reverseInner ? t.land(b, t.lnot(a)) : t.land(t.lnot(a), b);
        for (bool aRight : {false, true}) {
          Term conj = aRight ? t.land(either, a) : t.land(a, either);
          assert(conj == (aRight ? t.land(b, a) : t.land(a, b)));
          auto rawOr = (*solver)->mkOr((*solver)->mkNot(rawA), rawB);
          assert(equivalent((*solver)->mkAnd(rawA, rawOr), conj));
          Term disj = aRight ? t.lor(both, a) : t.lor(a, both);
          assert(disj == (aRight ? t.lor(b, a) : t.lor(a, b)));
          auto rawAnd = (*solver)->mkAnd((*solver)->mkNot(rawA), rawB);
          assert(equivalent((*solver)->mkOr(rawA, rawAnd), disj));
        }
      }
    }
  }
  Term pAndQ = t.land(p, q), pOrQ = t.lor(p, q);
  assert(t.land(pAndQ, t.lor(t.lnot(pAndQ), r)) == t.land(pAndQ, r));
  assert(t.lor(pOrQ, t.land(r, t.lnot(pOrQ))) == t.lor(pOrQ, r));
  // Nearby patterns keep their operand: neither fold scans deeper than the
  // operand's own children or matches an unrelated negation.
  Term hole = t.symbol("hole", boolean);
  auto kept = [&](bool isAnd, Term a, Term other) {
    Term e = isAnd ? t.land(a, other) : t.lor(a, other);
    return t.substitute(e, other, hole) == (isAnd ? t.land(a, hole) : t.lor(a, hole));
  };
  assert(kept(false, p, t.land(q, r)));
  assert(kept(false, p, t.land(q, t.land(r, p))));
  assert(kept(false, p, t.land(q, t.land(t.lnot(p), r))));
  assert(kept(false, p, t.land(t.lnot(q), r)));
  assert(kept(true, p, t.lor(q, r)));
  assert(kept(true, p, t.lor(q, t.lor(t.lnot(p), r))));
  assert(kept(true, p, t.lor(t.lnot(q), r)));
  assert(kept(true, p, t.lor(q, t.land(p, r))));
  unsigned test = 0;
  auto check = [&](Term condition, Term expression, Term expected) {
    ++test;
    enc.facts = {};
    enc.learn(condition, enc.facts);
    Term simplified = enc.assuming(expression);
    if (simplified != expected)
      std::fprintf(stderr, "Boolean path-fact case %u did not fold\n", test);
    assert(simplified == expected);
    assert((*solver)->checkSatAssuming(
               {t.solverTerm(condition), t.solverTerm(t.lnot(t.eq(expression, simplified)))}) ==
           camada::CheckResult::UNSAT);
    enc.facts = {};
    assert(enc.assuming(expression) == expression);
  };

  check(p, p, t.boolean(true));
  check(t.lnot(p), p, t.boolean(false));
  check(p, t.land(p, q), q);
  check(t.lnot(p), t.lor(p, q), q);
  check(p, t.lor(t.land(p, q), t.lnot(p)), q);
  check(t.land(p, t.land(q, t.lnot(r))), r, t.boolean(false));
  check(t.land(p, q), t.land(p, q), t.boolean(true));
  check(t.lnot(t.lor(p, q)), p, t.boolean(false));
  check(t.lnot(t.lor(p, q)), q, t.boolean(false));
  check(t.lor(p, q), t.lor(p, q), t.boolean(true));
  check(t.lor(p, q), p, p); // neither disjunct is implied
  check(t.lnot(t.land(p, q)), t.land(p, q), t.boolean(false));
  check(t.lnot(t.land(p, q)), p, p); // neither conjunct is refuted
  check(t.ite(p, q, t.boolean(false)), q, t.boolean(true));
  check(t.lnot(t.ite(p, t.boolean(true), q)), q, t.boolean(false));
  // Data keeps its terms: a Boolean fact folds conditions, not a value chosen
  // by one, so that two paths still store the same term (Encoder::assuming).
  Term choice = t.ite(p, t.bv(7, 32), t.bv(9, 32));
  check(p, choice, choice);
  check(t.lnot(p), choice, choice);
  check(p, t.eq(choice, t.bv(7, 32)), t.boolean(true));

  // A range on a nested choice can rule out a constant arm, determining
  // the guard even though no comparison against that guard was assumed.
  Term inner = t.ite(q, t.bv(8466, 32), t.bv(8640, 32));
  Term state = t.ite(p, inner, t.bv(8640, 32));
  check(t.slt(state, t.bv(8513, 32)), p, t.boolean(true));
  check(t.ult(state, t.bv(8513, 32)), p, t.boolean(true));
  Term flipped = t.ite(p, t.bv(8640, 32), inner);
  check(t.slt(flipped, t.bv(8513, 32)), p, t.boolean(false));
  check(t.ult(flipped, t.bv(8513, 32)), p, t.boolean(false));
  check(t.slt(state, t.bv(9000, 32)), p, p); // both arms fit
  check(t.sgt(state, t.bv(8500, 32)), p, p); // either guard is possible
  Term negative = t.ite(p, t.ite(q, t.bv(-3, 32), t.bv(-2, 32)), t.bv(5, 32));
  check(t.slt(negative, t.bv(0, 32)), p, t.boolean(true));
  Term largeGuard = t.land(t.land(p, q), r);
  Term largeArm = t.symbol("largeArm", (*solver)->mkBVSort(32));
  Term guardedState = t.ite(largeGuard, largeArm, t.bv(8640, 32));
  check(t.slt(guardedState, t.bv(8513, 32)), p, p); // guard inference is bounded
  Term unknown = t.symbol("unknown", (*solver)->mkBVSort(32));
  Term mixed = t.ite(p, unknown, t.bv(8640, 32));
  check(t.slt(mixed, t.bv(8513, 32)), p, t.boolean(true));

  // Alternatives for the same value imply their enclosing interval.
  Term member = t.symbol("member", (*solver)->mkBVSort(32));
  Term members = t.eq(member, t.bv(1, 32));
  for (unsigned n = 2; n <= 6; ++n)
    members = t.lor(members, t.eq(member, t.bv(n, 32)));
  check(members, t.ult(member, t.bv(1, 32)), t.boolean(false));
  check(members, t.ult(t.bv(6, 32), member), t.boolean(false));
  Term remaining = members;
  for (unsigned n : {1, 3, 4, 5, 6})
    remaining = t.land(remaining, t.lnot(t.eq(member, t.bv(n, 32))));
  check(remaining, t.eq(member, t.bv(2, 32)), t.boolean(true));
  Term notMembers = t.lnot(t.eq(member, t.bv(1, 32)));
  for (unsigned n = 2; n <= 6; ++n)
    notMembers = t.land(notMembers, t.lnot(t.eq(member, t.bv(n, 32))));
  check(t.lnot(notMembers), t.ult(t.bv(6, 32), member), t.boolean(false));
  Term negativeMembers = t.lor(t.eq(member, t.bv(-3, 32)), t.eq(member, t.bv(-1, 32)));
  check(negativeMembers, t.slt(t.bv(0, 32), member), t.boolean(false));
  Term wideMember = t.symbol("wideMember", (*solver)->mkBVSort(64));
  Term wideMembers = t.lor(t.eq(wideMember, t.bv(-3, 64)), t.eq(wideMember, t.bv(1, 64)));
  check(wideMembers, t.slt(wideMember, t.bv(-3, 64)), t.boolean(false));
  // The enclosing interval does not encode holes or correlations.
  Term sparse = t.lor(t.eq(member, t.bv(1, 32)), t.eq(member, t.bv(6, 32)));
  check(sparse, t.eq(member, t.bv(3, 32)), t.eq(member, t.bv(3, 32)));
  Term otherMember = t.symbol("otherMember", (*solver)->mkBVSort(32));
  Term unrelated = t.lor(t.eq(member, t.bv(1, 32)), t.eq(otherMember, t.bv(2, 32)));
  check(unrelated, t.ult(member, t.bv(3, 32)), t.ult(member, t.bv(3, 32)));
  // A large alternative DAG gives up within the shared search budget.
  Term large = members;
  for (unsigned n = 7; n <= 80; ++n)
    large = t.lor(large, t.eq(member, t.bv(n, 32)));
  check(large, t.eq(member, t.bv(99, 32)), t.eq(member, t.bv(99, 32)));

  // A joined numeric hull can be coarser than the Boolean facts retained
  // beside it. Recover the singleton without scanning the whole guard.
  enc.facts = {};
  enc.learn(t.lnot(t.eq(member, t.bv(3, 32))), enc.facts);
  enc.learn(t.lnot(t.eq(member, t.bv(4, 32))), enc.facts);
  enc.facts.set(Encoder::key(member), {Term(), Terms::Bounds{2, 4, 2, 4}});
  assert(t.isTrue(enc.assuming(t.eq(member, t.bv(2, 32)))));
  assert((*solver)->checkSatAssuming({
             t.solverTerm(t.ule(t.bv(2, 32), member)),
             t.solverTerm(t.ule(member, t.bv(4, 32))),
             t.solverTerm(t.lnot(t.eq(member, t.bv(3, 32)))),
             t.solverTerm(t.lnot(t.eq(member, t.bv(4, 32)))),
             t.solverTerm(t.lnot(t.eq(member, t.bv(2, 32))))}) == camada::CheckResult::UNSAT);
  enc.facts = {};
  enc.learn(t.lnot(t.eq(member, t.bv(3, 32))), enc.facts);
  enc.facts.set(Encoder::key(member), {Term(), Terms::Bounds{2, 4, 2, 4}});
  assert(enc.assuming(t.eq(member, t.bv(2, 32))) == t.eq(member, t.bv(2, 32)));
  enc.facts = {};

  for (unsigned high : {9, 10}) {
    enc.facts = {};
    for (unsigned n = 3; n <= high; ++n)
      enc.facts.set(Encoder::key(t.eq(member, t.bv(n, 32))),
                    {t.boolean(false), std::nullopt});
    enc.facts.set(Encoder::key(member), {Term(), Terms::Bounds{2, high, 2, high}});
    Term eq = t.eq(member, t.bv(2, 32));
    assert(enc.assuming(eq) == (high == 9 ? t.boolean(true) : eq));
  }
  enc.facts = {};

  // Enumeration near UINT64_MAX uses offsets, without wrapping its loop.
  enc.facts.set(Encoder::key(t.eq(wideMember, t.bv(-2, 64))),
                {t.boolean(false), std::nullopt});
  enc.facts.set(Encoder::key(t.eq(wideMember, t.bv(-1, 64))),
                {t.boolean(false), std::nullopt});
  enc.facts.set(Encoder::key(wideMember),
                {Term(), Terms::Bounds{UINT64_MAX - 2, UINT64_MAX, -3, -1}});
  assert(t.isTrue(enc.assuming(t.eq(wideMember, t.bv(-3, 64)))));
  enc.facts = {};

  // Equal terms share exclusions learned before the equality, on either
  // root and across a later equality in the chain.
  Term a = t.symbol("a", (*solver)->mkBVSort(32));
  Term b = t.symbol("b", (*solver)->mkBVSort(32));
  Term c = t.symbol("c", (*solver)->mkBVSort(32));
  enc.facts = {};
  enc.learn(t.lnot(t.eq(a, t.bv(5, 32))), enc.facts);
  enc.learn(t.lnot(t.eq(b, t.bv(6, 32))), enc.facts);
  enc.learn(t.eq(a, b), enc.facts);
  enc.learn(t.eq(b, c), enc.facts);
  // A chain can end in a term with bounds, an unrecorded leaf, or
  // a constant whose bounds live on the last link. Alternate snapshots
  // after warming the same path to catch stale representative reuse.
  {
    auto chain = enc.facts;
    chain.set(Encoder::key(a), {b, std::nullopt});
    chain.set(Encoder::key(b), {c, std::nullopt});
    chain.set(Encoder::key(c), {Term(), Terms::Bounds{2, 9, 2, 9}});
    auto sibling = chain;
    assert(enc.root(chain, a) == c);
    auto bounds = enc.known(chain, a);
    assert(bounds && bounds->uhi == 9);
    Term leaf = t.symbol("leaf", (*solver)->mkBVSort(32));
    chain.set(Encoder::key(c), {leaf, std::nullopt});
    assert(!enc.known(chain, a));
    assert(enc.root(chain, a) == leaf);
    chain.set(Encoder::key(leaf), {t.bv(7, 32), Terms::Bounds{7, 7, 7, 7}});
    assert(enc.root(chain, b) == t.bv(7, 32));
    bounds = enc.known(chain, a);
    assert(bounds && bounds->ulo == 7);
    assert(enc.root(sibling, a) == c);
    bounds = enc.known(sibling, a);
    assert(bounds && bounds->ulo == 2);
    assert(chain.find(Encoder::key(a))->equal == b);
  }
  Term assumptions = t.land(t.land(t.lnot(t.eq(a, t.bv(5, 32))),
                                   t.lnot(t.eq(b, t.bv(6, 32)))),
                            t.land(t.eq(a, b), t.eq(b, c)));
  for (Term x : {a, b, c})
    for (unsigned n : {5, 6}) {
      Term eq = t.eq(x, t.bv(n, 32));
      assert(t.isFalse(enc.assuming(eq)));
      assert((*solver)->checkSatAssuming({t.solverTerm(assumptions), t.solverTerm(eq)}) ==
             camada::CheckResult::UNSAT);
    }
  enc.facts = {};
  Term sumA = t.add(a, t.bv(7, 32)), sumB = t.add(b, t.bv(3, 32));
  enc.learn(t.lnot(t.eq(sumA, t.bv(5, 32))), enc.facts);
  enc.learn(t.lnot(t.eq(sumB, t.bv(6, 32))), enc.facts);
  enc.learn(t.eq(sumA, sumB), enc.facts);
  for (Term x : {sumA, sumB})
    for (unsigned n : {5, 6})
      assert(t.isFalse(enc.assuming(t.eq(x, t.bv(n, 32)))));
  enc.facts = {};

  // Every cancellation below reduces to a == b. Keep exclusions from
  // either side and leave the adjacent value feasible.
  for (Term fact : {t.eq(t.add(a, c), t.add(c, b)), t.eq(t.sub(c, a), t.sub(c, b)),
                    t.eq(t.bvxor(a, c), t.bvxor(c, b)), t.eq(t.bvnot(a), t.bvnot(b)),
                    t.eq(t.sub(a, b), t.bv(0, 32)), t.eq(t.bv(0, 32), t.bvxor(a, b))}) {
    enc.facts = {};
    enc.learn(t.lnot(t.eq(a, t.bv(5, 32))), enc.facts);
    enc.learn(t.lnot(t.eq(b, t.bv(6, 32))), enc.facts);
    enc.learn(fact, enc.facts);
    for (Term side : {a, b})
      for (unsigned n : {5, 6, 7})
        assert(t.isFalse(enc.assuming(t.eq(side, t.bv(n, 32)))) == (n != 7));
  }
  enc.facts = {};

  // Normalizing a comparison against a constant moves its exclusion
  // onto the input. Carry it across distinct wrapping bijections in both
  // directions, without excluding the adjacent feasible value.
  Term lhs = t.bvxor(t.sub(t.bv(11, 32), a), t.bv(0x55, 32));
  Term rhs = t.bvnot(t.sub(b, t.bv(9, 32)));
  Term equal = t.eq(lhs, rhs);
  Term notL = t.lnot(t.eq(lhs, t.bv(13, 32)));
  Term notR = t.lnot(t.eq(rhs, t.bv(17, 32)));
  for (Term fact : {notL, notR, equal})
    enc.learn(fact, enc.facts);
  for (Term side : {lhs, rhs})
    for (unsigned n : {13, 17, 18}) {
      Term eq = t.eq(side, t.bv(n, 32));
      bool excluded = n != 18;
      assert(t.isFalse(enc.assuming(eq)) == excluded);
      auto result = (*solver)->checkSatAssuming(
          {t.solverTerm(notL), t.solverTerm(notR), t.solverTerm(equal), t.solverTerm(eq)});
      assert(result == (excluded ? camada::CheckResult::UNSAT : camada::CheckResult::SAT));
    }
  enc.facts = {};

  enc.learn(p, enc.facts);
  auto parent = enc.facts;
  enc.learn(q, enc.facts);
  auto left = enc.facts;
  assert(t.isTrue(enc.assuming(t.land(p, q))));
  enc.facts = parent;
  enc.learn(t.lnot(q), enc.facts);
  auto right = enc.facts;
  assert(t.isFalse(enc.assuming(t.land(p, q))));
  enc.facts = parent;
  assert(enc.assuming(t.land(p, q)) == q);
  // A select's index folds as the rest of the term does, so a pointer read
  // there and used elsewhere stays one term (tdh_sys_config's bases select).
  {
    auto bv64 = (*solver)->mkBVSort(64);
    Term arr = t.symbol("arr", (*solver)->mkArraySort(bv64, bv64));
    Term i = t.symbol("i", bv64), j = t.symbol("j", bv64), pick = t.ite(p, i, j);
    assert(enc.assuming(t.eq(t.select(arr, pick), pick)) == t.eq(t.select(arr, i), i));
  }
  assert(Encoder::join(*left.find(Encoder::key(p)), *right.find(Encoder::key(p)))->equal ==
         t.boolean(true));
  assert(!Encoder::join(*left.find(Encoder::key(q)), *right.find(Encoder::key(q))));
  enc.facts = {};
  assert(enc.assuming(t.land(p, q)) == t.land(p, q));
  assert(!t.isTrue(t.land(p, q)));

  // Left-associated disjunction chains from if / else-if / else collapse from
  // the right back to the enclosing guard, while non-complementary arms keep
  // their existing left node shared.
  Term g = t.symbol("g", boolean), s = t.symbol("s", boolean);
  Term g0 = t.land(g, p);
  Term e0 = t.land(g, t.lnot(p));
  Term g1 = t.land(e0, q);
  Term e1 = t.land(e0, t.lnot(q));
  Term g2 = t.land(e1, r);
  Term e2 = t.land(e1, t.lnot(r));
  Term joined = t.lor(t.lor(t.lor(g0, g1), g2), e2);
  assert(joined == g);
  Term pq = t.lor(p, q);
  assert(t.lor(pq, q) == pq);
  assert(t.isTrue(t.lor(pq, t.lnot(q))));
  assert(t.lor(pq, t.land(q, r)) == pq);
  assert(t.lor(t.lor(p, t.land(q, r)), q) == pq);
  // Complementary right child with a non-matching left child collapses only
  // the complementary pair.
  assert(t.lor(t.lor(s, t.land(g, p)), t.land(g, t.lnot(p))) == t.lor(s, g));
  // (not u or not v) or (u and v) is true, in either pairing and order and
  // with negated literals; other disjunctions keep their terms (#794).
  for (Term u : {p, t.lnot(p)})
    for (Term v : {q, t.lnot(q)})
      for (bool swapOr : {false, true})
        for (bool swapSides : {false, true}) {
          Term either = swapOr ? t.lor(t.lnot(v), t.lnot(u)) : t.lor(t.lnot(u), t.lnot(v));
          Term both = t.land(u, v);
          assert(t.isTrue(swapSides ? t.lor(both, either) : t.lor(either, both)));
        }
  assert(!t.isTrue(t.lor(t.lor(t.lnot(p), r), t.land(p, q))));
  assert(!t.isTrue(t.lor(t.lor(t.lnot(p), t.lnot(q)), t.land(p, r))));
  // An if (p1 && ... && pn) join at a true guard, whatever the first two
  // arms have folded to: the arms in order, then the last one first.
  Term ps[] = {p, q, r, s};
  for (unsigned n = 2; n <= 4; ++n) {
    std::vector<Term> arms;
    Term prefix = t.boolean(true);
    for (unsigned i = 0; i < n; ++i) {
      arms.push_back(t.land(prefix, t.lnot(ps[i])));
      prefix = t.land(prefix, ps[i]);
    }
    arms.push_back(prefix);
    Term inOrder = t.boolean(false);
    for (Term a : arms)
      inOrder = t.lor(inOrder, a);
    assert(t.isTrue(inOrder));
    Term reduced = t.lor(t.lnot(p), t.lnot(q)); // what lor(not p, p and not q) may become
    for (unsigned i = 2; i < arms.size(); ++i)
      reduced = t.lor(reduced, arms[i]);
    assert(t.isTrue(reduced));
  }
  // The same for if (p || q): p, then not p and q, then not p and not q.
  assert(t.isTrue(t.lor(t.lor(p, q), t.land(t.lnot(p), t.lnot(q)))));
  // Non-complementary arms do not distribute and rebuild the shared left node.
  Term shared = t.lor(s, t.land(g, p));
  Term nonComp = t.lor(shared, t.land(g, q));
  assert(t.substitute(nonComp, shared, r) == t.lor(r, t.land(g, q)));
  // Replacing a term by itself must not make it look absent afterwards.
  assert(t.substitute(nonComp, g, g) == nonComp);
  assert(t.substitute(nonComp, g, r) == t.lor(t.lor(s, t.land(r, p)), t.land(r, q)));
  // A call that returns null when p and an object when not p and q, then
  // a branch on the result not being null, folded under the path's facts
  // to not p and q: the guard settles that compound condition by its
  // operands, and the arm it contradicts drops out, leaving the guard of
  // the object's return, whose spine later folds look up (#792).
  Term object = t.land(t.land(g, t.lnot(p)), q);
  Term returned = t.lor(t.land(g, p), object);
  assert(t.land(returned, t.land(t.lnot(p), q)) == object);
  assert(t.land(returned, t.lnot(t.land(t.lnot(p), q))) == t.land(g, p));
  assert(t.land(object, t.land(p, r)) == t.boolean(false));
  // Compound facts at different depths share one bounded lookup without
  // inventing the missing child or changing negated-condition handling.
  Term deep = p;
  for (unsigned i = 0; i < 40; ++i)
    deep = t.land(deep, t.symbol("deep." + std::to_string(i), boolean));
  deep = t.land(deep, q);
  Term compound = t.land(p, q);
  assert(t.land(deep, compound) == deep);
  assert(t.isFalse(t.land(deep, t.lnot(compound))));
  assert(t.isFalse(t.land(deep, t.land(t.lnot(p), r))));
  assert(t.land(deep, t.lnot(t.land(t.lnot(p), r))) == deep);
  Term unsettled = t.land(deep, t.land(p, r));
  assert(unsettled != deep && !t.isFalse(unsettled));
  // A fact past the original lookup bound remains unavailable.
  Term beyond = p;
  for (unsigned i = 0; i < 80; ++i)
    beyond = t.land(beyond, t.symbol("beyond." + std::to_string(i), boolean));
  beyond = t.land(beyond, q);
  assert(t.land(beyond, compound) != beyond);
}
