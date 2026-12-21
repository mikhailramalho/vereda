// Stage concurrency: guarded finite events, independent of the SC encoding.
#pragma once
#include "encode/terms.h"
#include <cstdint>
#include <optional>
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
};

// Collection owns identities and guards; a consistency backend only consumes
// this ledger. Reads already have fresh values used by local SSA and checks.
struct Events {
  std::vector<Event> events;
  struct Initial { Term object, value; unsigned width; };
  std::vector<Initial> initial;
  // A create edge uses the destination guard. A successful join can
  // have a narrower guard than the marker at the call.
  struct Edge { size_t from, to; Term guard = {}; };
  std::vector<Edge> edges;
  // Inclusive event indices. Collection proves that each disjoint range
  // can be scheduled contiguously, including any enabled prefix of it.
  struct Section { size_t first, last; };
  std::vector<Section> sections;
};
// Scheduling coverage is independent of the cuts used to build the ledger.
enum class ScheduleCoverage { Partial, Complete };
ScheduleCoverage sequentiallyConsistent(encode::Terms &, const Events &);
// Return the first join if the ledger fits the serial probe budget.
// Decide before scheduling so other ledgers keep their assertion order.
std::optional<size_t> serialEscapeJoin(encode::Terms &, const Events &);
// Try one order for a concrete violation of a pointer admission obligation.
// A miss says nothing about other schedules. No temporary constraints remain.
bool serialEscape(encode::Terms &, const Events &, size_t join,
                  const std::vector<Term> &invalid);
} // namespace vereda::concurrency
