// Compare PDR with exhaustive reachability for every two-bit deterministic map.
#undef NDEBUG
#include "pdr/pdr.h"
#include "solver/solver.h"
#include <cassert>
using namespace vereda;
int main() {
  for (unsigned map = 0; map < 256; ++map) {
    auto created = solver::create(camada::SolverKind::Bitwuzla, true);
    assert(created);
    auto s = std::move(*created);
    encode::Terms t(*s);
    auto x = t.symbol("x", s->mkBVSort(2));
    auto post = t.bv(0, 2);
    for (unsigned i = 0; i < 4; ++i)
      post = t.ite(t.eq(x, t.bv(i, 2)), t.bv((map >> (2 * i)) & 3, 2), post);
    auto init = t.eq(x, t.bv(0, 2));
    auto bad = t.eq(x, t.bv(3, 2));
    solver::PDRQueries queries(t, {x}, {post}, init, t.boolean(true), bad);
    pdr::Engine engine(queries);
    unsigned seen = 0, state = 0;
    while (!(seen & (1u << state))) {
      seen |= 1u << state;
      state = (map >> (2 * state)) & 3;
    }
    bool safe = !(seen & 8);
    // Yield after each query, including inside literal dropping and propagation.
    assert(engine.advance(0) == pdr::Result::Progress);
    auto result = pdr::Result::Progress;
    for (unsigned step = 0; step < 8192 && result == pdr::Result::Progress;
         ++step)
      {
        result = engine.advance(1);
        assert(engine.workSpent() <= step + 1);
        assert(queries.queryCount() <= engine.workSpent());
        assert(engine.workSpent() + engine.workAvailable() == step + 1);
      }
    assert(result == (safe ? pdr::Result::Proved : pdr::Result::Inconclusive));
    if (safe)
      assert(queries.certify(engine.invariant()));
    // An invariant excluding the initial state is rejected independently.
    assert(!queries.certify({{-1, -2}}));
  }
  // Nondeterministic inputs preserve a relation between two registers.
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto s = std::move(*created);
  encode::Terms t(*s);
  auto x = t.symbol("x", s->mkBVSort(3));
  auto y = t.symbol("y", s->mkBVSort(3));
  auto u = t.symbol("u", s->mkBVSort(3));
  auto init = t.land(t.eq(x, t.bv(0, 3)), t.eq(y, t.bv(0, 3)));
  solver::PDRQueries queries(t, {x, y}, {t.add(x, u), t.add(y, u)}, init,
                             t.boolean(true), t.ult(x, y));
  pdr::Engine engine(queries);
  auto result = pdr::Result::Progress;
  for (unsigned step = 0; step < 65536 && result == pdr::Result::Progress;
       ++step)
    result = engine.advance(1);
  assert(result == pdr::Result::Proved);
  // The final certificate must wait until all four rechecks are paid.
  solver::PDRQueries trivial(t, {x}, {x}, t.boolean(true), t.boolean(true),
                             t.boolean(false));
  pdr::Engine paid(trivial);
  assert(paid.advance(1) == pdr::Result::Progress);
  assert(trivial.queryCount() == 1);
  assert(paid.advance(3) == pdr::Result::Progress);
  assert(paid.workAvailable() == 3 && trivial.queryCount() == 1);
  assert(paid.advance(0) == pdr::Result::Progress);
  assert(trivial.queryCount() == 1);
  assert(paid.advance(1) == pdr::Result::Proved);
  assert(paid.workSpent() == 5 && trivial.queryCount() == 5);
  // An unreachable loop cannot hide an error in the acyclic prefix.
  solver::PDRQueries prefix(t, {x}, {x}, t.boolean(false), t.boolean(false),
                            t.boolean(false), t.boolean(true));
  assert(!prefix.certify({}));
  pdr::Engine unreachableLoop(prefix);
  assert(unreachableLoop.advance(64) == pdr::Result::Inconclusive);
  assert(unreachableLoop.workSpent() <= 64);
  assert(unreachableLoop.workAvailable() != 0);
}
