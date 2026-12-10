// Stage driver: align a failure-depth hint with the requested BMC schedule.
#pragma once
#include <cstdint>
#include <limits>
#include <optional>

namespace vereda::driver {
inline std::optional<unsigned> failureStartBound(unsigned hint, unsigned step, unsigned limit,
                                  bool unlimited) {
  if (!hint || !step)
    return std::nullopt;
  uint64_t jumps = (uint64_t(hint) - 1 + step - 1) / step;
  uint64_t bound = 1 + jumps * step;
  if (bound > std::numeric_limits<unsigned>::max() - uint64_t(step) ||
      (!unlimited && bound > limit))
    return std::nullopt;
  return unsigned(bound);
}
} // namespace vereda::driver
