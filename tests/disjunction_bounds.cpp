// Disjunctive bounds hold on every alternative and never cross paths.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <llvm/ADT/DenseMap.h>
#include <cassert>
#include <optional>
#include <string>

using vereda::encode::Term;
using vereda::encode::Terms;

int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  Terms t(**solver);
  auto word = (*solver)->mkBVSort(32);
  Term x = t.symbol("x", word), y = t.symbol("y", word);
  Term p = t.symbol("p", (*solver)->mkBoolSort());
  llvm::DenseMap<const void *, std::pair<Term, Terms::Bounds>> facts;
  auto known = [&](const Term &v) -> std::optional<Terms::Bounds> {
    auto it = facts.find(v.id());
    return it == facts.end() ? std::nullopt : std::optional<Terms::Bounds>(it->second.second);
  };
  auto verify = [&](Term assumption) {
    for (const auto &[id, fact] : facts) {
      const auto &[v, b] = fact;
      unsigned w = v.width();
      Term ok = t.land(t.ule(t.bv(b.ulo, w), v), t.ule(v, t.bv(b.uhi, w)));
      ok = t.land(ok, t.land(t.sle(t.bv(b.slo, w), v), t.sle(v, t.bv(b.shi, w))));
      for (uint64_t n : b.excluded)
        ok = t.land(ok, t.lnot(t.eq(v, t.bv(n, w))));
      assert((*solver)->checkSatAssuming({t.solverTerm(assumption),
                                          t.solverTerm(t.lnot(ok))}) == camada::CheckResult::UNSAT);
    }
  };
  auto check = [&](Term condition, bool holds = true) {
    facts.clear();
    t.narrow(condition, holds, known, [&](const Term &v, const Terms::Bounds &b) {
      facts[v.id()] = {v, b};
    });
    verify(holds ? condition : t.lnot(condition));
  };
  auto less = [&](Term a, int n) { return t.slt(a, t.bv(n, 32)); };
  auto greater = [&](Term a, int n) { return t.slt(t.bv(n, 32), a); };
  Term condition = t.lor(t.land(less(x, 5), less(y, 3)),
                         t.land(less(x, 8), greater(y, 9)));
  check(condition);
  assert(t.decide(less(x, 8), known) == 1);
  assert(!known(y));
  assert(t.decide(less(x, 5), known) == -1);
  check(t.lnot(condition), false);
  assert(t.decide(less(x, 8), known) == 1);
  check(t.lor(less(x, 5), greater(x, 10)));
  assert(!known(x)); // the interval hull does not encode the gap
  check(t.lor(less(x, 5), less(y, 3)));
  assert(!known(x) && !known(y));

  // Both alternatives exclude 5, but only one excludes 6.
  Term no5 = t.lnot(t.eq(x, t.bv(5, 32))), no6 = t.lnot(t.eq(x, t.bv(6, 32)));
  check(t.lor(t.land(t.land(p, no5), no6), t.land(t.lnot(p), no5)));
  assert(t.decide(t.eq(x, t.bv(5, 32)), known) == 0);
  assert(t.decide(t.eq(x, t.bv(6, 32)), known) == -1);

  Term phi = t.ite(p, x, y);
  Term selected = t.ite(p, t.ult(x, t.bv(10, 32)), t.ult(y, t.bv(10, 32)));
  check(selected);
  assert(t.decide(t.ult(phi, t.bv(10, 32)), known) == 1);
  assert(!known(x) && !known(y));
  check(selected, false);
  assert(t.decide(t.ult(phi, t.bv(10, 32)), known) == 0);
  check(t.ite(p, less(x, -3), less(y, -1)));
  assert(t.decide(less(phi, -1), known) == 1);

  // Branch-local facts cannot survive when a sibling permits any value.
  check(t.lor(p, less(x, 5)));
  assert(!known(x));

  // An outer bound known before narrow must survive when one alternative lacks
  // the term, without leaking the other alternative's tighter bound.
  Term outer = t.land(t.sle(t.bv(0, 32), x), less(x, 10));
  for (Term disj : {t.lor(less(x, 5), less(y, 3)), t.lor(less(y, 3), less(x, 5))}) {
    facts.clear();
    t.narrow(outer, true, known, [&](const Term &v, const Terms::Bounds &b) {
      facts[v.id()] = {v, b};
    });
    t.narrow(disj, true, known, [&](const Term &v, const Terms::Bounds &b) {
      facts[v.id()] = {v, b};
    });
    verify(t.land(outer, disj));
    assert(t.decide(t.sle(t.bv(0, 32), x), known) == 1);
    assert(t.decide(less(x, 10), known) == 1);
    assert(t.decide(less(x, 5), known) == -1);
    assert(!known(y));
  }

  facts.clear();
  assert(t.decide(less(phi, -1), known) == -1);
  // Deep alternatives give up safely under the shared split/depth budgets.
  Term deep = less(x, 1);
  for (unsigned i = 0; i < 40; ++i)
    deep = t.lor(t.land(t.symbol("g" + std::to_string(i), (*solver)->mkBoolSort()), less(x, 2)), deep);
  check(deep);
  assert(!known(x));
}
