// Stage pdr: property-directed reachability over finite bit-vector state.
#pragma once
#include "solver/pdr_queries.h"
#include <vector>

namespace vereda::pdr {
enum class Result { Progress, Proved, Inconclusive };
class Engine {
public:
  explicit Engine(solver::PDRQueries &queries) : q(queries), frames(2) {}
  // Make the frontier safe and propagate clauses once. Each reachability
  // depth is interleaved with the existing BMC base schedule.
  Result advance();
  const solver::ClauseFrame &invariant() const { return frames.back(); }

private:
  struct Obligation {
    solver::BitCube cube;
    size_t level;
  };
  solver::PDRQueries &q;
  std::vector<solver::ClauseFrame> frames;
  std::vector<Obligation> pending;
  bool stopped = false;
};
} // namespace vereda::pdr
