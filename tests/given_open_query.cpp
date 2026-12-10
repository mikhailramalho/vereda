// Contextual folding around range queries must leave each query's scratch intact.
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
  Term x = t.symbol("x", word), y = t.symbol("y", word);
  Term cond = t.ult(x, t.bv(10, 32));
  Term value = t.ite(t.ult(x, t.bv(20, 32)), t.bv(3, 32), t.bv(7, 32));
  Term sum = t.add(x, t.bv(1, 32));
  Term cmp = t.ult(sum, t.bv(12, 32));
  auto known = [&](const Term &e) -> std::optional<Terms::Bounds> {
    if (e == x) return Terms::Bounds{0, 9, 0, 9};
    return std::nullopt;
  };
  for (unsigned i = 0; i < 2; ++i) {
    assert(t.decide(cmp, known) == 1);
    assert(t.given(value, cond, true) == t.bv(3, 32));
    auto r = t.range(sum, known);
    assert(r && r->lo == 1 && r->hi == 10);
    // decided builds comparison terms with truth present; given must return
    // early throughout this walk, including when assumed rebuilds an ite.
    Term less = t.ult(x, y);
    Term expr = t.ite(less, sum, value);
    unsigned comparisons = 0;
    auto truth = [&](const Term &) { ++comparisons; return -1; };
    Term result = t.assuming(expr, known, 256, truth);
    assert(result == t.ite(less, sum, t.bv(3, 32)));
    assert(comparisons > 1);
    assert(t.decide(cmp, known) == 1);
  }
}
