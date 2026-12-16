// Stage concurrency: eager SC read-from and from-read via a source clock.
#include "concurrency/events.h"
#include <unordered_map>

namespace vereda::concurrency {
void sequentiallyConsistent(encode::Terms &t, const Events &ledger) {
  auto events = ledger.events;
  // When all byte ranges are concrete and every overlap is a whole-cell
  // overlap, their bytes necessarily have the same latest source. Coalesce
  // those cells without changing clocks, indices or lifecycle edges. Any
  // symbolic location or partial overlap retains the general byte encoding.
  std::vector<std::pair<size_t, size_t>> cells;
  std::unordered_map<const void *, std::pair<Term, size_t>> owners;
  bool wholeCells = true;
  for (size_t i = 0; i < events.size() && wholeCells;) {
    if (!events[i].memory) { ++i; continue; }
    size_t end = i + 1;
    while (end < events.size() && events[end].memory &&
           events[end].clock == events[i].clock) ++end;
    for (size_t b = i; b < end; ++b) {
      if (!t.constant(events[b].object)) { wholeCells = false; break; }
      auto cell = std::make_pair(events[i].object, end - i);
      auto [it, inserted] = owners.emplace(events[b].object.id(), cell);
      if (!inserted && it->second != cell) { wholeCells = false; break; }
    }
    cells.emplace_back(i, end);
    i = end;
  }
  if (wholeCells)
    for (auto [begin, end] : cells) {
      auto &first = events[begin];
      for (size_t b = begin + 1; b < end; ++b) {
        auto &byte = events[b];
        first.value = t.concat(byte.value, first.value);
        if (first.initialValue)
          first.initialValue = t.concat(byte.initialValue, first.initialValue);
        if (first.readValue)
          first.readValue = t.concat(byte.readValue, first.readValue);
        byte.kind = Event::Local;
      }
      first.width = first.value.width();
    }
  auto require = [&](Term g, Term c) { t.addConstraint(t.lor(t.lnot(g), c)); };
  for (auto edge : ledger.edges) {
    const auto &a = events[edge.from], &b = events[edge.to];
    require(b.guard, a.guard);
    require(b.guard, t.ult(a.clock, b.clock));
  }
  // Construction order is topological within each finite unwound thread, including
  // calls. Disabled events can always be placed between their neighbours.
  std::vector<Term> previous;
  for (const auto &e : events) {
    if (previous.size() <= e.thread)
      previous.resize(e.thread + 1);
    require(e.guard, t.ult(t.bv(0, 64), e.clock));
    if (previous[e.thread] && previous[e.thread] != e.clock)
      t.addConstraint(t.ult(previous[e.thread], e.clock));
    previous[e.thread] = e.clock;
  }
  auto alias = [&](const Event &a, const Event &b) {
    if (a.memory != b.memory || a.width != b.width) return t.boolean(false);
    return a.memory ? t.eq(a.object, b.object) : t.boolean(a.object == b.object);
  };
  for (size_t i = 0; i < events.size(); ++i) {
    const auto &r = events[i];
    if (r.kind != Event::Read && r.kind != Event::Write && r.kind != Event::RMW && r.kind != Event::AtomicGate)
      continue;
    // Same-object communication events need distinct positions. Independent
    // events may tie; breaking such ties gives an SC linearization.
    for (size_t j = 0; j < i; ++j) {
      const auto &w = events[j];
      // Program order already orders distinct same-thread instruction clocks.
      if (r.thread != w.thread &&
          (r.kind == Event::Write || r.kind == Event::RMW ||
           w.kind == Event::Write || w.kind == Event::RMW) && !t.isFalse(alias(r, w)))
        require(t.land(alias(r, w), t.land(r.guard, w.guard)), t.lnot(t.eq(r.clock, w.clock)));
    }
    if (r.kind == Event::Write)
      continue;
    Term observed = r.kind == Event::RMW ? r.readValue : r.value;
    // A scheduling gate only observes whether the verifier lock is free or
    // owned by this thread. Avoid fresh data bits for that projection.
    auto matches = [&](Term value) {
      if (r.kind == Event::AtomicGate)
        return t.lor(t.eq(value, t.bv(0, 64)),
                     t.eq(t.extract(value, 63, 32), t.bv(r.thread + 1, 32)));
      return t.eq(observed, value);
    };
    Term source = t.symbol("sc_source_" + std::to_string(i), t.solver().mkBVSort(64));
    Term choices = r.initialValue ? t.land(t.eq(source, t.bv(0, 64)), matches(r.initialValue))
                                  : t.boolean(false);
    for (const auto &init : ledger.initial)
      if (!r.memory && init.object == r.object && init.width == r.width)
        choices = t.lor(choices, t.land(t.eq(source, t.bv(0, 64)),
                                       matches(init.value)));
    for (const auto &w : events) {
      if (&w == &r || (w.kind != Event::Write && w.kind != Event::RMW) || t.isFalse(alias(r, w)))
        continue;
      choices = t.lor(choices, t.land(t.land(alias(r, w), w.guard), t.land(t.eq(source, w.clock),
                                                     matches(w.value))));
      // No intervening write: every write preceding r is no later than its
      // source. This avoids cubic read/source/other-write enumeration.
      require(t.land(r.guard, t.land(alias(r, w), t.land(w.guard, t.ult(w.clock, r.clock)))),
              t.ule(w.clock, source));
    }
    require(r.guard, t.land(choices, t.ult(source, r.clock)));
  }
}
} // namespace vereda::concurrency
