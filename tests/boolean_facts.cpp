// Boolean path facts fold leaves and compound expressions without leaking
// into sibling paths, joins or the term builder's global caches.
#undef NDEBUG
#include "encode/encoder.h"
#include "solver/solver.h"
#include <llvm/IR/DataLayout.h>
#include <cassert>
#include <cstdio>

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
  Term unknown = t.symbol("unknown", (*solver)->mkBVSort(32));
  Term mixed = t.ite(p, unknown, t.bv(8640, 32));
  check(t.slt(mixed, t.bv(8513, 32)), p, t.boolean(true));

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
  assert(Encoder::join(*left.find(Encoder::key(p)), *right.find(Encoder::key(p)))->equal ==
         t.boolean(true));
  assert(!Encoder::join(*left.find(Encoder::key(q)), *right.find(Encoder::key(q))));
  enc.facts = {};
  assert(enc.assuming(t.land(p, q)) == t.land(p, q));
  assert(!t.isTrue(t.land(p, q)));
}
