// Stage concurrency: eager SC read-from and from-read via a source clock.
#include "concurrency/events.h"

namespace vereda::concurrency {
void sequentiallyConsistent(encode::Terms &t, const Events &ledger) {
  const auto &events = ledger.events;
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
    Term source = t.symbol("sc_source_" + std::to_string(i), t.solver().mkBVSort(64));
    Term choices = t.boolean(false);
    for (const auto &init : ledger.initial)
      if (init.object == r.object && init.width == r.width)
        choices = t.lor(choices, t.land(t.eq(source, t.bv(0, 64)),
                                       matches(init.value)));
    for (const auto &w : events) {
      if (&w == &r || (w.kind != Event::Write && w.kind != Event::RMW) || !compatible(r, w))
        continue;
      choices = t.lor(choices, t.land(w.guard, t.land(t.eq(source, w.clock),
                                                     matches(w.value))));
      // No intervening write: every write preceding r is no later than its
      // source. This avoids cubic read/source/other-write enumeration.
      require(t.land(r.guard, t.land(w.guard, t.ult(w.clock, r.clock))),
              t.ule(w.clock, source));
    }
    require(r.guard, t.land(choices, t.ult(source, r.clock)));
  }
}
} // namespace vereda::concurrency
