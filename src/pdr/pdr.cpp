// Stage pdr: blocking, literal-dropping generalization and clause propagation.
#include "pdr/pdr.h"

namespace vereda::pdr {
using solver::BitCube;
using solver::QueryAnswer;
Result Engine::advance() {
  if (stopped)
    return Result::Inconclusive;
  auto stop = [&] {
    stopped = true;
    return Result::Inconclusive;
  };
  BitCube model;
  for (;;) {
    while (!pending.empty()) {
      auto [cube, level] = pending.back();
      auto initiation = q.initial(cube);
      if (initiation != QueryAnswer::Unsat || level == 0)
        return stop();
      auto answer = q.predecessor(frames[level - 1], level == 1, cube, model);
      if (answer == QueryAnswer::Unknown)
        return stop();
      if (answer == QueryAnswer::Sat) {
        pending.push_back({std::move(model), level - 1});
        continue;
      }
      // Keep every learned clause initiated, including when its relative
      // predecessor query alone would permit dropping an initial-state bit.
      for (size_t bit = cube.size(); bit-- > 0;) {
        BitCube smaller = cube;
        smaller.erase(smaller.begin() + bit);
        if (q.initial(smaller) == QueryAnswer::Unsat &&
            q.predecessor(frames[level - 1], level == 1, smaller, model) ==
                QueryAnswer::Unsat)
          cube = std::move(smaller);
      }
      for (size_t i = 1; i <= level; ++i)
        frames[i].insert(cube);
      pending.pop_back();
    }
    auto answer = q.bad(frames.back(), model);
    if (answer == QueryAnswer::Unknown)
      return stop();
    if (answer == QueryAnswer::Sat) {
      pending.push_back({std::move(model), frames.size() - 1});
      continue;
    }
    break;
  }
  frames.emplace_back();
  for (size_t i = 1; i + 1 < frames.size(); ++i) {
    for (const auto &cube : frames[i]) {
      if (frames[i + 1].contains(cube))
        continue;
      auto push = q.predecessor(frames[i], false, cube, model);
      if (push == QueryAnswer::Unknown)
        return stop();
      if (push == QueryAnswer::Unsat)
        frames[i + 1].insert(cube);
    }
    if (frames[i] == frames[i + 1]) {
      if (!q.certify(frames[i]))
        return stop();
      frames.back() = frames[i];
      stopped = true;
      return Result::Proved;
    }
  }
  return Result::Progress;
}
} // namespace vereda::pdr
