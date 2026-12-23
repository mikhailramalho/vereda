// The equalities of a condition whose subterms are shared, as path guards
// are: L(k+1) = (L(k) and q(k)) and (L(k) and r(k)) has 2^k paths but five
// new nodes per level. An equality on the right of a 30-level L is found
// although L alone has more nodes than the walk's budget of 128, and one at
// the bottom of a 10-level L (51 nodes) is found although it sits 20
// levels down.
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
  Terms t(**solver);
  auto word = (*solver)->mkBVSort(32);
  int fresh = 0;
  auto lit = [&] {
    std::string n = std::to_string(fresh++);
    return t.ult(t.symbol("a" + n, word), t.symbol("b" + n, word));
  };
  auto shared = [&](Term l, int levels) {
    for (int i = 0; i < levels; ++i)
      l = t.land(t.land(l, lit()), t.land(l, lit()));
    return l;
  };
  auto finds = [&](const Term &cond, const Term &x, uint64_t v) {
    bool found = false;
    t.equalities(cond, true, [&](const Term &y, const Term &c) {
      found |= y == x && c == t.bv(v, 32);
    });
    return found;
  };

  Term z = t.symbol("z", word);
  assert(finds(t.land(shared(lit(), 30), t.eq(z, t.bv(9, 32))), z, 9));

  Term y = t.symbol("y", word);
  assert(finds(shared(t.eq(y, t.bv(7, 32)), 10), y, 7));
  // Long state-machine assumptions keep facts near the end of a chain.
  // Forty conjunctions and their leaves exceed the old 64-node budget.
  Term chain = t.eq(z, t.bv(11, 32));
  for (unsigned i = 0; i < 40; ++i)
    chain = t.land(lit(), chain);
  assert(finds(chain, z, 11));

  unsigned visited = 0;
  t.truths(shared(lit(), 40), true, [&](const Term &, bool) { ++visited; });
  assert(visited <= 129); // the root plus at most 128 literal visits

  auto collect = [&](Term condition, bool holds) {
    llvm::SmallVector<std::pair<Term, bool>, 16> result;
    t.truths(condition, holds, [&](const Term &x, bool h) { result.emplace_back(x, h); });
    return result;
  };
  Term condition = shared(t.eq(y, t.bv(7, 32)), 10);
  auto positive = collect(condition, true), negative = collect(condition, false);
  assert(positive != negative);
  assert(collect(condition, true) == positive);
  assert(collect(condition, false) == negative);
  // Callbacks may collect another condition, including enough new ones to
  // evict the cached list whose literals the outer call is still visiting.
  llvm::SmallVector<std::pair<Term, bool>, 16> nested;
  bool evicted = false;
  t.truths(condition, true, [&](const Term &x, bool h) {
    nested.emplace_back(x, h);
    assert(collect(condition, false) == negative);
    if (!evicted && x != condition) {
      evicted = true;
      for (unsigned i = 0; i < 4100; ++i)
        collect(lit(), true);
    }
  });
  assert(evicted && nested == positive);
  assert(collect(condition, true) == positive);
  assert(collect(condition, false) == negative);

  // entails answers by structure: a literal made after the guard is not
  // in it, one made before may be, below a conjunction or both disjuncts.
  Term p = lit(), q = lit();
  Term guard = t.land(shared(p, 3), t.lor(t.land(q, lit()), t.land(lit(), q)));
  assert(t.entails(guard, p) && t.entails(guard, q));
  assert(!t.entails(guard, lit()) && !t.entails(p, guard));

  // Alternate more guards than the hot set holds. Each implies a different
  // literal, including the last one whose left arm exceeds the summary walk.
  Term absent = lit(), deep = lit();
  for (unsigned i = 0; i < 530; ++i)
    deep = t.land(deep, lit());
  llvm::SmallVector<std::pair<Term, Term>, 16> guards;
  for (unsigned i = 0; i < 16; ++i) {
    Term common = lit();
    Term lhs = t.land(i == 15 ? deep : lit(), common);
    guards.emplace_back(t.lor(lhs, t.land(lit(), common)), common);
  }
  auto warm = [&](Term g) {
    for (unsigned i = 0; i < 4; ++i)
      assert(!t.entails(g, absent));
  };
  for (auto [g, common] : guards)
    warm(g);
  // The first positive query is after eviction and re-promotion. A miss in
  // an incomplete summary must still try the two immediate conjunctions.
  for (auto [g, common] : guards) {
    warm(g);
    assert(t.entails(g, common));
    assert(!t.entails(g, p));
  }
  return 0;
}
