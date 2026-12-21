// A read skips a store only when their constant index prefixes differ at
// the same width. Prefixes of different widths can still name one index.
#undef NDEBUG
#include "encode/terms.h"
#include "solver/solver.h"
#include <cassert>
int main() {
  auto solver = vereda::solver::create(camada::SolverKind::Bitwuzla);
  assert(solver);
  auto &s = **solver;
  vereda::encode::Terms t(s);
  auto a = t.symbol("a", s.mkArraySort(s.mkBVSort(64), s.mkBVSort(8)));
  auto y = t.symbol("y", s.mkBVSort(56)), z = t.symbol("z", s.mkBVSort(56));
  auto i = t.symbol("i", s.mkBVSort(48));
  auto stored = t.store(a, t.concat(t.bv(1, 8), y), t.bv(42, 8));
  // 0x0100 ++ i equals 0x01 ++ y when y = 0x00 ++ i: the store may alias.
  auto wide = t.concat(t.bv(0x0100, 16), i);
  assert(t.select(stored, wide) != t.select(a, wide));
  // 0x02 ++ z never equals 0x01 ++ y: the store is skipped.
  auto other = t.concat(t.bv(2, 8), z);
  assert(t.select(stored, other) == t.select(a, other));
}
