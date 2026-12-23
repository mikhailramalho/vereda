// Contextual bounds must be recomputed after a new global bound.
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
  // Exercise a nonempty summary, both polarities, and an empty summary.
  for (unsigned test = 0; test < 3; ++test) {
    Term x = t.symbol("x" + std::to_string(test), word);
    Term y = t.symbol("y" + std::to_string(test), word);
    Term cond = test == 0 ? t.ult(x, y)
                : test == 1 ? t.ule(y, x) : t.eq(x, y);
    bool holds = test != 1;
    Term choice = t.ite(t.ult(x, t.bv(10, 32)), t.bv(1, 32), t.bv(2, 32));
    assert(t.given(choice, cond, holds) == choice);
    assert(t.given(choice, cond, holds) == choice);
    t.bound(y, 5);
    assert(t.given(choice, cond, holds) == t.bv(1, 32));
    assert(t.given(choice, cond, holds) == t.bv(1, 32));
  }
  // The original prototype's value-only invalidation example.
  Term x = t.symbol("cache_x", word), y = t.symbol("cache_y", word);
  Term cond = t.ult(y, t.bv(20, 32));
  Term choice = t.ite(t.ult(x, t.bv(10, 32)), t.bv(1, 32), t.bv(2, 32));
  assert(t.given(choice, cond, true) == choice);
  t.bound(x, 5);
  assert(t.given(choice, cond, true) == t.bv(1, 32));
  // Boolean terms also fold under contextual range bounds.
  Term z = t.symbol("bool_z", word);
  assert(t.given(t.ult(z, t.bv(10, 32)), t.ult(z, t.bv(5, 32)), true) ==
         t.boolean(true));
  assert(t.given(t.ult(z, t.bv(5, 32)), t.ule(t.bv(5, 32), z), true) ==
         t.boolean(false));
  // Equal intervals with different excluded values must remain distinct.
  // Revisit the first guard after growing the pool and the guard maps.
  auto first = t.eq(z, t.bv(1, 32));
  for (unsigned i = 1; i <= 512; ++i) {
    auto other = t.eq(z, t.bv(i, 32));
    assert(t.given(z, other, false) == z);
    assert(t.given(first, other, false) == (i == 1 ? t.boolean(false) : first));
  }
  assert(t.given(first, first, false) == t.boolean(false));
  // A guarded read folds to a constant index. An answer obtained with a
  // pinned value must not escape the solver scope that supplied it.
  Term small = t.ult(z, t.bv(10, 32)), one = t.bv(1, 32), two = t.bv(2, 32);
  Term array = t.symbol("a", (*solver)->mkArraySort(word, word));
  Term read = t.select(array, t.ite(small, one, two));
  Term left = t.select(array, one), right = t.select(array, two);
  assert(t.given(read, small, true) == left);
  assert(t.given(read, small, false) == right);
  auto mark = t.markConstraints();
  t.pinSelect(array, one, two);
  assert(t.given(read, small, true) == two);
  assert(t.given(read, small, false) == right);
  t.rollbackConstraints(mark);
  assert(t.given(read, small, true) == left);
  assert(t.given(read, small, false) == right);
  t.releaseWalkTables();
  return 0;
}
