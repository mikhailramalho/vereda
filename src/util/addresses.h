// Stage util: the addresses memory never gives an object, for the stages
// that reason about addresses before any object is placed.
#pragma once
#include <cstdint>

namespace vereda {

// Only a heap object can start in the first page, and none lies in the last.
inline constexpr uint64_t PageSize = 4096;
// Every heap object starts at a nonzero multiple of this.
inline constexpr uint64_t HeapAlign = 16;

} // namespace vereda
