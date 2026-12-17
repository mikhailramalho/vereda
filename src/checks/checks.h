// Stage checks: property checks collected during the walk. Each is a term
// that is satisfiable only if the property is violated, tagged with its
// property and source location so one walk can serve several properties.
#pragma once
#include "encode/terms.h"
#include "ir/debug.h"
#include <algorithm>
#include <map>
#include <string>
#include <tuple>
#include <vector>

namespace vereda::checks {

enum class Property { NonTermination, Deadlock, DataRace, Assertion, ArithmeticOverflow, Shift, DivisionByZero, CountZero, FloatCastOverflow, Alignment, UninitialisedRead, ArrayBounds,
                      InvalidFree, FreeNonDynamic, FreeOffset, DoubleFree, NullDereference, CodeDereference, InvalidPointer,
                      UseAfterFree, SameObject, MemcpyBounds, MemsetBounds, MemcmpBounds, HeapArrayBounds, ObjectBounds, HeapObjectBounds, ExpiredPointer, MemoryLeak, Unwinding, Recursion };

struct Check {
  Property property;
  ir::SourceLoc loc;
  std::string comment; // the callee, e.g. "__VERIFIER_assert"
  std::string expr;    // the asserted expression's source text, if any
  unsigned index;      // per function and kind from 1 (number)
  encode::Term violated;
  // An unwinding assertion of a loop whose maximum trip count SCEV knows:
  // the smallest bound that unwinds it; 0 otherwise.
  unsigned unwindsAt = 0;
  // Only loop and recursion cuts can be discharged by increasing the bound.
  bool boundCut = false;
  const void *loopHeader = nullptr; // loop unwinding claims only

  // Copied loop cuts remain separate proof obligations but share a public id.
  const void *origin = nullptr;

  // Internal base-walk candidate obligation; excluded from program verdicts.
  size_t baseCandidate = SIZE_MAX;

  bool isUnwinding() const {
    return property == Property::Unwinding || property == Property::Recursion;
  }

  // ESBMC's property class, which ESBMC derives from the comment: a comment
  // its table does not name, as of the count-zero, float-cast and alignment
  // checks and of unwinding and recursion unwinding assertions (ESBMC 8.8),
  // makes an assertion.
  const char *kind() const {
    switch (property) {
    case Property::DataRace: return "data-race";
    case Property::Deadlock: return "deadlock";
    case Property::ArithmeticOverflow: return "arithmetic-overflow";
    case Property::Shift: return "shift-undefined-behavior";
    case Property::DivisionByZero: return "division-by-zero";
    case Property::UninitialisedRead: return "uninitialised-variable";
    case Property::ArrayBounds: return "array-bounds-violated";
    case Property::HeapArrayBounds: return "heap-array-bounds-violated";
    case Property::ObjectBounds: return "object-out-of-bounds";
    case Property::HeapObjectBounds: return "heap-object-out-of-bounds";
    case Property::ExpiredPointer: return "expired-pointer-dereference";
    case Property::InvalidFree: return "invalid-pointer-freed";
    case Property::FreeNonDynamic: return "free-non-dynamic-memory";
    case Property::FreeOffset: return "free-non-zero-offset";
    case Property::DoubleFree: return "invalidated-dynamic-object-freed";
    case Property::NullDereference: return "null-pointer-dereference";
    // ESBMC gives a data object called as code an assertion id.
    case Property::CodeDereference: return "assertion";
    case Property::UseAfterFree: return "invalidated-dynamic-object";
    case Property::InvalidPointer: return "invalid-pointer-dereference";
    case Property::SameObject: return "same-object-violation";
    case Property::MemcpyBounds: return "memcpy-out-of-bounds";
    case Property::MemsetBounds: return "memset-out-of-bounds";
    case Property::MemcmpBounds: return "memcmp-out-of-bounds";
    case Property::MemoryLeak: return "memory-leak";
    default: return "assertion";
    }
  }

  // ESBMC's property id, e.g. "main.assertion.1".
  std::string id() const { return loc.function + "." + kind() + "." + std::to_string(index); }
};

// The order of ESBMC's results table: by file, function, position, comment.
inline bool before(const Check &a, const Check &b) {
  return std::tie(a.loc.file, a.loc.function, a.loc.line, a.loc.col, a.comment) <
         std::tie(b.loc.file, b.loc.function, b.loc.line, b.loc.col, b.comment);
}

using Checks = std::vector<Check>;

// Numbers each function's checks of one kind from 1 in that order, as ESBMC
// does, so an id does not depend on the order of the walk. Unwinding
// assertions are numbered with the assertions, at the loop's or the
// recursive call's position.
inline void number(Checks &checks) {
  std::vector<Check *> order;
  for (Check &c : checks)
    if (c.baseCandidate == SIZE_MAX)
      order.push_back(&c);
  std::stable_sort(order.begin(), order.end(),
                   [](const Check *a, const Check *b) { return before(*a, *b); });
  std::map<std::pair<std::string, std::string>, unsigned> counts;
  std::map<std::tuple<const void *, std::string, std::string>, unsigned> originals;
  for (Check *c : order) {
    auto kind = std::make_pair(c->loc.function, std::string(c->kind()));
    if (c->origin) {
      auto [it, inserted] = originals.try_emplace(
          std::make_tuple(c->origin, kind.first, kind.second), 0);
      if (inserted)
        it->second = ++counts[kind];
      c->index = it->second;
    } else
      c->index = ++counts[kind];
  }
}

} // namespace vereda::checks
