// Stage concurrency: eager SC read-from and from-read via a source clock.
#include "concurrency/events.h"
#include <algorithm>
#include <bit>

namespace vereda::concurrency {
void sequentiallyConsistent(encode::Terms &t, const Events &ledger) {
  const auto &events = ledger.events;
  auto require = [&](Term g, Term c) { t.addConstraint(t.lor(t.lnot(g), c)); };
  // Clocks express order only. Rank-compress any satisfying assignment,
  // including disabled events in the program-order chains, to at most one
  // positive rank per event. Keeping zero for initialization therefore needs
  // only bit_width(event count) bits, without bounding schedules or prefixes.
  // The collector and lifecycle constraints still use the same 64-bit symbols.
  const unsigned clockBits = std::max(1u, unsigned(std::bit_width(events.size())));
  if (clockBits < 64)
    for (const auto &e : events)
      t.addConstraint(t.eq(t.extract(e.clock, 63, clockBits), t.bv(0, 64 - clockBits)));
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
  // A balanced outer begin excludes every other thread until its first
  // enabled outer end. An open prefix has no such end and keeps excluding
  // other threads. Scan backwards so each begin sees precisely the later
  // ends of its thread; balance guarantees the first enabled one closes it.
  // Using any later enabled end is equivalent: program order puts the first
  // closing end before it. No constraint requires a region to complete.
  std::vector<const Event *> regions;
  std::vector<Term> inside(events.size(), t.boolean(false));
  std::vector<Term> open(previous.size(), t.boolean(false));
  size_t occurrence = 0;
  for (const auto &e : events)
    if (e.kind == Event::AtomicBegin || e.kind == Event::AtomicEnd) {
      regions.push_back(&e);
    }
  for (const auto &e : events) {
    inside[occurrence++] = open[e.thread];
    if (e.kind == Event::AtomicBegin)
      open[e.thread] = t.lor(open[e.thread], e.guard);
    if (e.kind == Event::AtomicEnd)
      open[e.thread] = t.land(open[e.thread], t.lnot(e.guard));
  }
  for (const auto &e : events) {
    if (regions.empty()) break;
    std::vector<Term> ended(previous.size(), t.boolean(false));
    for (auto it = regions.rbegin(); it != regions.rend(); ++it) {
      const auto &region = **it;
      if (region.thread == e.thread) continue;
      if (region.kind == Event::AtomicEnd)
        ended[region.thread] = t.lor(ended[region.thread],
            t.land(region.guard, t.ult(region.clock, e.clock)));
      if (region.kind == Event::AtomicBegin)
        require(t.land(region.guard, e.guard),
            t.lor(t.ult(e.clock, region.clock), ended[region.thread]));
    }
  }
  auto compatible = [](const Event &a, const Event &b) {
    return a.object == b.object && a.width == b.width;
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
           w.kind == Event::Write || w.kind == Event::RMW) && compatible(r, w))
        require(t.land(r.guard, w.guard), t.lnot(t.eq(r.clock, w.clock)));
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
    Term source = t.zext(t.symbol("sc_source_" + std::to_string(i),
                                  t.solver().mkBVSort(clockBits)), 64 - clockBits);
    Term choices = t.boolean(false);
    Term laterLocal = t.boolean(false);
    Term endedAfter = t.boolean(false);
    for (size_t j = events.size(); j-- > 0;) {
      const auto &w = events[j];
      if (w.thread == r.thread && j < i && w.kind == Event::AtomicEnd)
        endedAfter = t.lor(endedAfter, w.guard);
      if (&w == &r || (w.kind != Event::Write && w.kind != Event::RMW) || !compatible(r, w))
        continue;
      // Program order excludes future local sources. Of the preceding local
      // writes, only the last enabled one can source the read or supply the
      // strongest local lower bound on its source clock.
      bool local = w.thread == r.thread;
      if (local && (j > i || w.clock == r.clock)) continue;
      Term enabled = w.guard;
      if (local) {
        enabled = t.land(enabled, t.lnot(laterLocal));
        laterLocal = t.lor(laterLocal, w.guard);
        // A last local write inside an unclosed balanced region must supply
        // this observation: no foreign instruction can intervene. Keep the
        // ordinary SC constraints too; this entailed data equality avoids
        // rediscovering store forwarding through clock comparisons.
        require(t.land(r.guard, t.land(enabled,
                    t.land(inside[j], t.lnot(endedAfter)))), matches(w.value));
      }
      choices = t.lor(choices, t.land(enabled, t.land(t.eq(source, w.clock),
                                                     matches(w.value))));
      // No intervening write: every write preceding r is no later than its
      // source. This avoids cubic read/source/other-write enumeration.
      require(t.land(r.guard, t.land(enabled, local ? t.boolean(true) : t.ult(w.clock, r.clock))),
              t.ule(w.clock, source));
    }
    for (const auto &init : ledger.initial)
      if (init.object == r.object && init.width == r.width)
        choices = t.lor(choices, t.land(t.lnot(laterLocal),
            t.land(t.eq(source, t.bv(0, 64)), matches(init.value))));
    require(r.guard, t.land(choices, t.ult(source, r.clock)));
  }
}
} // namespace vereda::concurrency
