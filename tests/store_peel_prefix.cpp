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

  auto bytes = t.symbol("bytes", s.mkArraySort(s.mkBVSort(96), s.mkBVSort(8)));
  auto off = t.symbol("off", s.mkBVSort(64));
  auto obj = t.concat(t.bv(7, 32), off);
  auto zero = t.bv(0, 96), value = t.bv(99, 8);
  assert(t.select(t.store(bytes, zero, value), obj) == t.select(bytes, obj));
  assert(t.select(t.store(bytes, obj, value), zero) == t.select(bytes, zero));
  auto same = t.concat(t.bv(7, 32), t.bv(0, 64));
  assert(t.select(t.store(bytes, obj, value), same) != t.select(bytes, same));

  auto mask = t.bv(0xff00ff, 64);
  auto middle = t.extract(off, 15, 8);
  assert(t.extract(t.bvand(off, mask), 15, 8) == t.bv(0, 8));
  assert(t.extract(t.bvor(off, mask), 15, 8) == middle);
  assert(t.extract(t.bvxor(off, mask), 15, 8) == middle);
  auto small = t.urem(off, t.bv(13, 64));
  auto otherMask = t.symbol("otherMask", s.mkBVSort(64));
  auto bounded = t.range(t.bvand(otherMask, small));
  assert(bounded && bounded->hi <= 12);
  auto negated = t.range(t.bvnot(small));
  assert(negated && negated->lo == UINT64_MAX - 12);
}
