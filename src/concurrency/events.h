// Stage concurrency: guarded finite events, independent of the SC encoding.
#pragma once
#include "encode/terms.h"
#include <cstdint>
#include <vector>

namespace vereda::concurrency {
using encode::Term;
struct Event {
  // AtomicBegin/AtomicEnd delimit outermost regions only when collection has
  // proved balanced nesting on every complete path. Prefixes may stop inside.
  enum Kind { Local, Read, Write, RMW, AtomicGate, AtomicBegin, AtomicEnd,
              Create, Join, End } kind = Local;
  unsigned thread = 0;
  uint64_t position = 0;
  Term guard, clock, object, value;
  unsigned width = 0;
  size_t trace = 0;
  bool memory = false; // Byte locations use symbolic object/offset equality.
  Term initialValue;
  Term readValue; // RMW observes before, then writes at the same clock.
  bool buffered = false; // Ordinary TSO store, one flush per instruction.
  bool drain = false; // Earlier local stores must already be visible.
};

// Collection owns identities and guards; a consistency backend only consumes
// this ledger. Reads already have fresh values used by local SSA and checks.
struct Events {
  std::vector<Event> events;
  struct Initial { Term object, value; unsigned width; };
  std::vector<Initial> initial;
  struct Edge { size_t from, to; };
  std::vector<Edge> edges;
};
// Scheduling coverage is independent of the cuts used to build the ledger.
enum class ScheduleCoverage { Partial, Complete };
ScheduleCoverage consistent(encode::Terms &, const Events &);
} // namespace vereda::concurrency
