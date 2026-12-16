// Stage concurrency: guarded finite events, independent of the SC encoding.
#pragma once
#include "encode/terms.h"
#include <cstdint>
#include <vector>

namespace vereda::concurrency {
using encode::Term;
struct Event {
  enum Kind { Local, Read, Write, Create, Join, End } kind = Local;
  unsigned thread = 0;
  uint64_t position = 0;
  Term guard, clock, object, value;
  unsigned width = 0;
  size_t trace = 0;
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
void sequentiallyConsistent(encode::Terms &, const Events &);
} // namespace vereda::concurrency
