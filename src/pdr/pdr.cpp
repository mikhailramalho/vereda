// Stage pdr: resumable blocking, generalization and clause propagation.
#include "pdr/pdr.h"
#include <algorithm>
#include <limits>

namespace vereda::pdr {
using solver::BitCube;
using solver::QueryAnswer;
Result Engine::advance(uint64_t work) {
  if (stopped)
    return Result::Inconclusive;
  auto stop = [&] {
    stopped = true;
    return Result::Inconclusive;
  };
  credit += std::min(work, std::numeric_limits<uint64_t>::max() - credit);
  auto pay = [&](uint64_t cost = 1) {
    if (credit < cost)
      return false;
    credit -= cost;
    spent += cost;
    return true;
  };
  BitCube model;
  for (;;) {
    switch (phase) {
    case Phase::Bad: {
      if (!pay())
        return Result::Progress;
      auto answer = q.bad(frames.back(), model);
      if (answer == QueryAnswer::Unknown)
        return stop();
      if (answer == QueryAnswer::Sat) {
        pending.push_back({std::move(model), frames.size() - 1});
        phase = Phase::Initial;
      } else {
        frames.emplace_back();
        propagationLevel = 1;
        propagation.assign(frames[1].begin(), frames[1].end());
        propagationIndex = 0;
        phase = Phase::Propagate;
      }
      break;
    }
    case Phase::Initial:
      if (!pending.back().level)
        return stop();
      if (!pay())
        return Result::Progress;
      if (q.initial(pending.back().cube) != QueryAnswer::Unsat)
        return stop();
      phase = Phase::Predecessor;
      break;
    case Phase::Predecessor: {
      if (!pay())
        return Result::Progress;
      auto &o = pending.back();
      auto answer =
          q.predecessor(frames[o.level - 1], o.level == 1, o.cube, model);
      if (answer == QueryAnswer::Unknown)
        return stop();
      if (answer == QueryAnswer::Sat) {
        pending.push_back({std::move(model), o.level - 1});
        phase = Phase::Initial;
      } else {
        generalized = o.cube;
        drop = generalized.size();
        phase = Phase::DropInitial;
      }
      break;
    }
    case Phase::DropInitial:
      if (!drop) {
        for (size_t i = 1; i <= pending.back().level; ++i)
          frames[i].insert(generalized);
        pending.pop_back();
        phase = pending.empty() ? Phase::Bad : Phase::Initial;
      } else {
        if (!pay())
          return Result::Progress;
        smaller = generalized;
        smaller.erase(smaller.begin() + drop - 1);
        if (q.initial(smaller) == QueryAnswer::Unsat)
          phase = Phase::DropPredecessor;
        else
          --drop;
      }
      break;
    case Phase::DropPredecessor: {
      if (!pay())
        return Result::Progress;
      auto level = pending.back().level;
      if (q.predecessor(frames[level - 1], level == 1, smaller, model) ==
          QueryAnswer::Unsat)
        generalized = std::move(smaller);
      --drop;
      phase = Phase::DropInitial;
      break;
    }
    case Phase::Propagate:
      if (propagationIndex < propagation.size()) {
        auto &cube = propagation[propagationIndex];
        if (frames[propagationLevel + 1].contains(cube)) {
          ++propagationIndex;
          break;
        }
        if (!pay())
          return Result::Progress;
        ++propagationIndex;
        auto answer =
            q.predecessor(frames[propagationLevel], false, cube, model);
        if (answer == QueryAnswer::Unknown)
          return stop();
        if (answer == QueryAnswer::Unsat)
          frames[propagationLevel + 1].insert(cube);
      } else if (frames[propagationLevel] == frames[propagationLevel + 1]) {
        phase = Phase::Certify;
      } else if (++propagationLevel + 1 < frames.size()) {
        propagation.assign(frames[propagationLevel].begin(),
                           frames[propagationLevel].end());
        propagationIndex = 0;
      } else {
        phase = Phase::Bad;
        return Result::Progress;
      }
      break;
    case Phase::Certify:
      // Reserve all four rechecks; no certification query is free.
      if (!pay(4))
        return Result::Progress;
      if (!q.certify(frames[propagationLevel]))
        return stop();
      frames.back() = frames[propagationLevel];
      stopped = true;
      return Result::Proved;
    }
  }
  return Result::Progress;
}
} // namespace vereda::pdr
