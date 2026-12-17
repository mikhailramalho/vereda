// Stage concurrency: SC and FIFO TSO read-from and from-read via a source clock.
#include "concurrency/events.h"
#include <algorithm>
#include <bit>
#include <unordered_map>
#include <unordered_set>

namespace vereda::concurrency {
ScheduleCoverage consistent(encode::Terms &t, const Events &ledger) {
  auto events = ledger.events;
  // Cut every concrete access at every access boundary. Between cuts the
  // same instructions touch every byte, so one latest source suffices for
  // the entire span. Symbolic addresses can introduce cuts anywhere.
  std::unordered_set<const void *> starts, ends;
  bool concrete = true;
  for (size_t i = 0; i < events.size(); ++i) {
    const auto &e = events[i];
    if (!e.memory) continue;
    if (!t.constant(e.object)) {
      concrete = false;
      break;
    }
    if (!i || !events[i - 1].memory || events[i - 1].clock != e.clock)
      starts.insert(e.object.id());
    if (i + 1 == events.size() || !events[i + 1].memory || events[i + 1].clock != e.clock)
      ends.insert(e.object.id());
  }
  // Keep the original clocks and indices even across cuts. Only the
  // read-from choices split, never the load, store or RMW itself.
  if (concrete)
    for (size_t begin = 0; begin < events.size();) {
      if (!events[begin].memory) { ++begin; continue; }
      size_t end = begin + 1;
      while (end < events.size() && !ends.contains(events[end - 1].object.id()) &&
             !starts.contains(events[end].object.id()))
        ++end;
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
      begin = end;
    }
  auto require = [&](Term g, Term c) { t.addConstraint(t.lor(t.lnot(g), c)); };
  // Rank all distinct instruction clocks from one, preserving ties across
  // threads. Along a thread the rank of instruction i is i plus a
  // nondecreasing gap bounded by the number of foreign instructions. This
  // keeps long local chains out of the strict-order search. Conversely,
  // adding the ordinal to such gaps gives strictly increasing clocks, all
  // at most count. Include disabled instructions to preserve prefix order.
  std::vector<std::vector<Term>> clocks;
  size_t count = 0;
  for (const auto &e : events) {
    if (clocks.size() <= e.thread)
      clocks.resize(e.thread + 1);
    auto &chain = clocks[e.thread];
    if (chain.empty() || chain.back() != e.clock) {
      chain.push_back(e.clock);
      ++count;
    }
  }
  // Reserve a distinct rank for every possible flush. These ranks can
  // occupy gaps in any instruction chain, including the issuing thread's.
  size_t flushes = 0;
  Term previousStore;
  for (const auto &e : events)
    if (e.buffered && e.clock != previousStore) {
      ++flushes;
      previousStore = e.clock;
    }
  count += flushes;
  const unsigned clockBits = std::max(1u, unsigned(std::bit_width(count)));
  size_t index = 0;
  for (const auto &chain : clocks) {
    size_t foreign = count - chain.size();
    unsigned bits = std::bit_width(foreign);
    Term previous;
    for (size_t i = 0; i < chain.size(); ++i) {
      Term gap = bits ? t.symbol("sc_gap_" + std::to_string(index++), t.solver().mkBVSort(bits))
                      : t.bv(0, 64);
      if (previous)
        t.addConstraint(t.ule(previous, gap));
      previous = gap;
      Term offset = bits ? t.zext(gap, 64 - bits) : gap;
      t.addConstraint(t.eq(chain[i], t.add(t.bv(i + 1, 64), offset)));
    }
    if (bits && previous)
      t.addConstraint(t.ule(previous, t.bv(foreign, bits)));
  }
  for (auto edge : ledger.edges) {
    const auto &a = events[edge.from], &b = events[edge.to];
    require(b.guard, a.guard);
    require(b.guard, t.ult(a.clock, b.clock));
  }
  // Program order and spawn edges use issue clocks. For memory visibility
  // replace each buffered store clock with its flush clock. Pending writes
  // at a prefix cut may always flush in FIFO order after the last instruction.
  if (flushes) {
    std::vector<Term> tail(clocks.size(), t.bv(0, 64));
    Term issue, flush;
    for (auto &e : events) {
      auto &last = tail[e.thread];
      if (e.drain || e.kind == Event::End || e.kind == Event::Create || e.kind == Event::Join ||
          (!e.memory && (e.kind == Event::Read || e.kind == Event::Write || e.kind == Event::RMW)))
        require(e.guard, t.ult(last, e.clock));
      if (!e.buffered) continue;
      if (issue != e.clock) {
        issue = e.clock;
        flush = t.zext(t.symbol("tso_flush_" + std::to_string(e.position),
                                t.solver().mkBVSort(clockBits)), 64 - clockBits);
        require(e.guard, t.land(t.ult(issue, flush), t.ult(last, flush)));
        last = t.ite(e.guard, flush, last);
      }
      e.clock = flush;
    }
  }
  // A balanced outer begin excludes every other thread until its first
  // enabled outer end. An open prefix has no such end and keeps excluding
  // other threads. Scan backwards so each begin sees precisely the later
  // ends of its thread; balance guarantees the first enabled one closes it.
  // Using any later enabled end is equivalent: program order puts the first
  // closing end before it. No constraint requires a region to complete.
  std::vector<const Event *> regions;
  std::vector<Term> inside(events.size(), t.boolean(false));
  std::vector<Term> open(clocks.size(), t.boolean(false));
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
    std::vector<Term> ended(clocks.size(), t.boolean(false));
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
  auto alias = [&](const Event &a, const Event &b) {
    if (a.memory != b.memory || a.width != b.width) return t.boolean(false);
    return a.memory ? t.eq(a.object, b.object) : t.boolean(a.object == b.object);
  };
  // After cutting, concrete spans are either identical or disjoint. One
  // symbolic address puts all bytes in one conservative alias class. Opaque
  // synchronization identities always use their own exact namespace.
  struct Cell {
    std::vector<size_t> accesses;
    bool shared = false;
    Term written, value;
  };
  std::unordered_map<const void *, Cell> memory, sync;
  std::vector<Cell *> cells(events.size());
  auto cellFor = [&](const Event &e) -> Cell & {
    return e.memory ? memory[concrete ? e.object.id() : nullptr] : sync[e.object.id()];
  };
  for (size_t i = 0; i < events.size(); ++i) {
    const auto &e = events[i];
    if (e.kind != Event::Read && e.kind != Event::Write && e.kind != Event::RMW && e.kind != Event::AtomicGate)
      continue;
    auto &cell = cellFor(e);
    if (cell.accesses.empty())
      cell.shared = e.memory && !concrete;
    else {
      const auto &first = events[cell.accesses.front()];
      // Events at the same instruction clock cannot forward to each other.
      if (first.thread != e.thread || first.width != e.width ||
          events[cell.accesses.back()].clock == e.clock)
        cell.shared = true;
    }
    cells[i] = &cell;
    cell.accesses.push_back(i);
  }
  for (size_t i = 0; i < events.size(); ++i) {
    if (!cells[i]) continue;
    auto &cell = *cells[i];
    const auto &r = events[i];
    Term observed = r.kind == Event::RMW ? r.readValue : r.value;
    // A scheduling gate only observes whether the verifier lock is free or
    // owned by this thread. Avoid fresh data bits for that projection.
    auto matches = [&](Term value) {
      if (r.kind == Event::AtomicGate)
        return t.lor(t.eq(value, t.bv(0, 64)),
                     t.eq(t.extract(value, 63, 32), t.bv(r.thread + 1, 32)));
      return t.eq(observed, value);
    };
    // Program order already selects the latest enabled store for a cell
    // used by one thread. Keep the clocks and guards for prefix checks and
    // observe the old state before applying an RMW's guarded update.
    if (!cell.shared) {
      if (r.kind != Event::Write) {
        Term initial = r.initialValue;
        if (!r.memory)
          for (const auto &init : ledger.initial)
            if (init.object == r.object && init.width == r.width)
              initial = init.value;
        Term ok = initial ? matches(initial) : t.boolean(false);
        if (cell.written)
          ok = t.ite(cell.written, matches(cell.value), ok);
        require(r.guard, ok);
      }
      if (r.kind == Event::Write || r.kind == Event::RMW) {
        cell.value = cell.value ? t.ite(r.guard, r.value, cell.value) : r.value;
        cell.written = cell.written ? t.lor(r.guard, cell.written) : r.guard;
      }
      continue;
    }
    // Same-object communication events need distinct positions. Independent
    // events may tie; breaking such ties gives an SC linearization.
    for (size_t j : cell.accesses) {
      if (j >= i) break;
      const auto &w = events[j];
      // Program order already orders distinct same-thread instruction clocks.
      if (r.thread != w.thread &&
          (r.kind == Event::Write || r.kind == Event::RMW ||
           w.kind == Event::Write || w.kind == Event::RMW) && !t.isFalse(alias(r, w)))
        require(t.land(alias(r, w), t.land(r.guard, w.guard)), t.lnot(t.eq(r.clock, w.clock)));
    }

    if (r.kind == Event::Write)
      continue;
    Term source = t.zext(t.symbol("sc_source_" + std::to_string(i),
                                  t.solver().mkBVSort(clockBits)), 64 - clockBits);
    Term choices = t.boolean(false);
    Term laterLocal = t.boolean(false);
    Term endedAfter = t.boolean(false);
    Term forwarded = t.boolean(false);
    for (size_t k = regions.empty() ? cell.accesses.size() : events.size(); k-- > 0;) {
      size_t j = regions.empty() ? cell.accesses[k] : k;
      const auto &w = events[j];
      if (w.thread == r.thread && j < i && w.kind == Event::AtomicEnd)
        endedAfter = t.lor(endedAfter, w.guard);
      if (&w == &r || (w.kind != Event::Write && w.kind != Event::RMW) || t.isFalse(alias(r, w)))
        continue;
      // Program order excludes future local sources. Of the preceding local
      // writes, only the last enabled aliasing one can source the read or supply the
      // strongest local lower bound on its source clock.
      bool local = w.thread == r.thread;
      if (local && (j > i || w.clock == r.clock)) continue;
      Term enabled = t.land(w.guard, alias(r, w));
      if (local) {
        enabled = t.land(enabled, t.lnot(laterLocal));
        laterLocal = t.lor(laterLocal, t.land(w.guard, alias(r, w)));
        // A pending local store outranks all visible foreign writes.
        // Its flush may tie the load (linearize the load first) or follow it.
        if (w.buffered)
          forwarded = t.lor(forwarded, t.land(enabled, t.eq(source, w.clock)));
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
    if (r.initialValue)
      choices = t.lor(choices, t.land(t.lnot(laterLocal),
          t.land(t.eq(source, t.bv(0, 64)), matches(r.initialValue))));
    for (const auto &init : ledger.initial)
      if (!r.memory && init.object == r.object && init.width == r.width)
        choices = t.lor(choices, t.land(t.lnot(laterLocal),
            t.land(t.eq(source, t.bv(0, 64)), matches(init.value))));
    require(r.guard, t.land(choices, t.lor(forwarded, t.ult(source, r.clock))));
  }
  // Rank compression above preserves every order. No round or context cap.
  return ScheduleCoverage::Complete;
}
} // namespace vereda::concurrency
