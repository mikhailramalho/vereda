// Stage pdr: property-directed reachability over finite bit-vector state.
#pragma once
#include "solver/pdr_queries.h"
#include <vector>

namespace vereda::pdr {
enum class Result { Progress, Proved, Inconclusive };
class Engine {
public:
  explicit Engine(solver::PDRQueries &queries) : q(queries), frames(2) {}
  // Add earned solver-query credits. Unused credit survives a propagation
  // round. No query runs without payment, including the four-query certificate.
  Result advance(uint64_t work = 1);
  uint64_t workSpent() const { return spent; }
  uint64_t workAvailable() const { return credit; }
  const solver::ClauseFrame &invariant() const { return frames.back(); }

private:
  struct Obligation {
    solver::BitCube cube;
    size_t level;
  };
  solver::PDRQueries &q;
  std::vector<solver::ClauseFrame> frames;
  std::vector<Obligation> pending;
  enum class Phase {
    Bad,
    Initial,
    Predecessor,
    DropInitial,
    DropPredecessor,
    Propagate,
    Certify
  };
  Phase phase = Phase::Bad;
  solver::BitCube generalized, smaller;
  size_t drop = 0, propagationLevel = 0, propagationIndex = 0;
  std::vector<solver::BitCube> propagation;
  uint64_t credit = 0, spent = 0;
  bool stopped = false;
};
} // namespace vereda::pdr
