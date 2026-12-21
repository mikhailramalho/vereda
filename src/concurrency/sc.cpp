// Stage concurrency: SC read-from via source clocks or per-thread memory snapshots.
#include "concurrency/events.h"
#include "util/unsupported.h"
#include <llvm/ADT/ScopeExit.h>
#include <algorithm>
#include <bit>
#include <limits>
#include <numeric>
#include <unordered_map>
#include <unordered_set>

namespace vereda::concurrency {
static constexpr size_t MaxPairs = 65536;

static void encodeSC(encode::Terms &t, const Events &ledger, Term serialJoin) {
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
  // Number event clocks in any interleaving, including disabled events
  // for prefix order. A clock is a step rank above a fixed slot. A step
  // is one instruction or a certified mutex section, whose instructions
  // take consecutive slots in program order. Each thread owns a disjoint
  // slot range, ordered by thread id, so equal ranks are ordered by thread
  // without pairwise disequalities and never interleave section interiors.
  // The rank of step i in its chain is i plus the number of preceding
  // foreign steps. These gaps never decrease, and any such gaps give strict
  // program order. Without sections each thread has a single slot.
  struct Clock { Term time; size_t slot; };
  struct Chain {
    std::vector<Clock> clocks;
    size_t steps = 0, longest = 0;
  };
  std::vector<Chain> clocks;
  size_t count = 0, section = 0;
  for (size_t i = 0; i < events.size(); ++i) {
    const auto &e = events[i];
    if (clocks.size() <= e.thread)
      clocks.resize(e.thread + 1);
    auto &chain = clocks[e.thread];
    if (!chain.clocks.empty() && chain.clocks.back().time == e.clock) continue;
    while (section < ledger.sections.size() && ledger.sections[section].last < i)
      ++section;
    size_t slot = 0;
    if (section < ledger.sections.size() && ledger.sections[section].first < i) {
      slot = chain.clocks.back().slot + 1;
    } else {
      ++chain.steps;
      ++count;
    }
    chain.longest = std::max(chain.longest, slot + 1);
    chain.clocks.push_back({e.clock, slot});
  }
  size_t slots = 0;
  for (const auto &chain : clocks) slots += chain.longest;
  const unsigned rankBits = std::max(1u, unsigned(std::bit_width(count)));
  const unsigned slotBits = slots ? std::bit_width(slots - 1) : 0;
  const unsigned clockBits = rankBits + slotBits;
  // Zero denotes initialization and UINT64_MAX denotes the final state.
  if (clockBits >= 64)
    throw Unsupported("SC clock too wide for slot and rank");
  // For the serial probe fix the same gaps to one valid assignment.
  // A worker follows main's prefix and all earlier workers. Main's
  // suffix follows every worker. No other clock constraints change.
  size_t index = 0, base = 0, prefix = 0;
  for (const auto &chain : clocks) {
    size_t foreign = count - chain.steps, ordinal = 0;
    bool main = &chain == &clocks.front();
    size_t before = main ? 0 : prefix;
    unsigned bits = std::bit_width(foreign);
    Term previous, rank;
    for (auto [time, slot] : chain.clocks) {
      if (!slot) {
        if (serialJoin && time == serialJoin) {
          prefix = ordinal;
          before = foreign;
        }
        Term gap = bits && !serialJoin
            ? t.symbol("sc_gap_" + std::to_string(index++), t.solver().mkBVSort(bits))
            : t.bv(before, bits ? bits : rankBits);
        if (previous)
          t.addConstraint(t.ule(previous, gap));
        previous = gap;
        Term offset = bits ? t.zext(gap, rankBits - bits) : gap;
        rank = t.add(t.bv(++ordinal, rankBits), offset);
      }
      Term clock = slotBits ? t.concat(rank, t.bv(base + slot, slotBits)) : rank;
      t.addConstraint(t.eq(time, t.zext(clock, 64 - clockBits)));
    }
    if (serialJoin && !main) prefix += chain.steps;
    base += chain.longest;
    if (bits && previous)
      t.addConstraint(t.ule(previous, t.bv(foreign, bits)));
  }
  // Event definitions above keep their public 64-bit clocks exact, including
  // uses outside SC with initialization/final-state sentinels. Only compare
  // clocks at the width proved sufficient by those definitions.
  auto clock = [&](Term time) { return t.extract(time, clockBits - 1, 0); };
  // For events of different threads, slot ranges decide whether equal
  // ranks satisfy strict clock order. A symbolic source still needs every bit.
  auto precedes = [&](const Event &a, const Event &b) {
    Term x = t.extract(a.clock, clockBits - 1, slotBits);
    Term y = t.extract(b.clock, clockBits - 1, slotBits);
    return a.thread < b.thread ? t.ule(x, y) : t.ult(x, y);
  };
  std::vector<std::vector<Events::Edge>> incoming(clocks.size());
  for (auto edge : ledger.edges) {
    const auto &a = events[edge.from], &b = events[edge.to];
    if (!edge.guard) edge.guard = b.guard;
    require(edge.guard, a.guard);
    require(edge.guard, precedes(a, b));
    incoming[b.thread].push_back(edge);
  }
  // Each entry is the last clock of another thread known to precede
  // this event whenever it runs. Walk back over guarded lifecycle edges.
  // Reaching the source proves its guard, so another edge can be taken
  // even across a join followed by a new create. A skipped join proves
  // nothing, regardless of its position in program order.
  using Prefix = std::unordered_map<unsigned, size_t>;
  std::unordered_map<size_t, Prefix> prefixes;
  auto past = [&](size_t i) -> const Prefix & {
    auto [it, fresh] = prefixes.try_emplace(i);
    auto &prefix = it->second;
    if (!fresh) return prefix;
    std::vector<size_t> todo{i};
    while (!todo.empty()) {
      size_t j = todo.back();
      todo.pop_back();
      for (const auto &edge : incoming[events[j].thread]) {
        if (edge.to > j || !t.entails(events[j].guard, edge.guard)) continue;
        unsigned thread = events[edge.from].thread;
        auto [pos, added] = prefix.try_emplace(thread, edge.from);
        if (!added && pos->second >= edge.from) continue;
        pos->second = edge.from;
        todo.push_back(edge.from);
      }
    }
    return prefix;
  };
  auto ordered = [&](size_t a, size_t b) {
    if (events[a].thread == events[b].thread)
      return a < b && events[a].clock != events[b].clock;
    const auto &prefix = past(b);
    auto pos = prefix.find(events[a].thread);
    return pos != prefix.end() && a <= pos->second;
  };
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
  std::unordered_map<const void *, std::unordered_set<const void *>> checkedClocks;
  for (const auto &e : events) {
    if (regions.empty()) break;
    // Coalesced bytes retain their instruction's clock and guard.
    bool fresh = checkedClocks[e.clock.id()].insert(e.guard.id()).second;
    if (e.kind == Event::Local && !fresh) continue;
    std::vector<Term> ended(clocks.size(), t.boolean(false));
    for (auto it = regions.rbegin(); it != regions.rend(); ++it) {
      const auto &region = **it;
      if (region.thread == e.thread) continue;
      if (region.kind == Event::AtomicEnd)
        ended[region.thread] = t.lor(ended[region.thread],
            t.land(region.guard, precedes(region, e)));
      if (region.kind == Event::AtomicBegin)
        require(t.land(region.guard, e.guard),
            t.lor(precedes(e, region), ended[region.thread]));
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
    Term written, value, common;
    size_t stores = 0;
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
    if (serialJoin && e.memory) continue; // linked in serialEscape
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
    if (e.kind == Event::Write || e.kind == Event::RMW) {
      if (!cell.stores)
        cell.common = e.value;
      else if (cell.common != e.value)
        cell.common = {};
      ++cell.stores;
    }
    cells[i] = &cell;
    cell.accesses.push_back(i);
  }
  // A large symbolic byte class can require a comparison and a value
  // match for every read/write pair. Instead, keep each writer's memory
  // after every instruction. A byte carries its last write clock along
  // with the complete value, including pointer provenance. Clock zero
  // denotes no enabled write by this thread at that address.
  struct Snapshot {
    size_t index;
    Term state;
  };
  std::vector<std::vector<Snapshot>> histories;
  Term empty;
  if (!concrete && memory.contains(nullptr)) {
    const auto &cell = memory.at(nullptr);
    const auto &first = events[cell.accesses.front()];
    size_t reads = 0;
    for (size_t i : cell.accesses)
      reads += events[i].kind != Event::Write;
    if (reads && !cell.common && cell.stores > MaxPairs / reads &&
        std::all_of(cell.accesses.begin(), cell.accesses.end(), [&](size_t i) {
          return events[i].width == first.width && events[i].object.width() == first.object.width();
        })) {
      histories.resize(clocks.size());
      empty = t.constArray(t.solver().mkBVSort(first.object.width()),
                           t.bv(0, clockBits + first.width));
      for (size_t i : cell.accesses) {
        const auto &w = events[i];
        if (w.kind != Event::Write && w.kind != Event::RMW) continue;
        auto &h = histories[w.thread];
        Term before = h.empty() ? empty : h.back().state;
        Term entry = t.concat(clock(w.clock), w.value);
        Term after = t.ite(w.guard, t.store(before, w.object, entry), before);
        if (!h.empty() && events[h.back().index].clock == w.clock)
          h.back().state = after;
        else
          h.push_back({i, after});
      }
    }
  }
  llvm::DenseMap<uint64_t, llvm::SmallVector<size_t, 4>> atomicEnds;
  if (!regions.empty())
    for (size_t i = 0; i < events.size(); ++i)
      if (events[i].kind == Event::AtomicEnd)
        atomicEnds[events[i].thread].push_back(i);
  llvm::DenseMap<const void *, llvm::SmallVector<const Events::Initial *, 2>> initialByObj;
  for (const auto &init : ledger.initial)
    initialByObj[init.object.id()].push_back(&init);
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
          if (auto it = initialByObj.find(r.object.id()); it != initialByObj.end())
            for (const Events::Initial *init : it->second)
              if (init->width == r.width)
                initial = init->value;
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
    if (r.kind == Event::Write)
      continue;
    if (r.memory && empty) {
      // The strictly increasing clocks within one thread make its visible
      // writes a prefix. Take the newest byte across the visible prefixes.
      // A read-modify-write must observe the state before its whole clock.
      Term latest = t.bv(0, clockBits);
      Term ok = r.initialValue ? matches(r.initialValue) : t.boolean(false);
      for (const auto &h : histories) {
        if (h.empty()) continue;
        Term available = empty;
        if (events[h.front().index].thread == r.thread) {
          for (const auto &[j, state] : h) {
            if (j >= i || events[j].clock == r.clock) break;
            available = state;
          }
        } else {
          for (const auto &[j, state] : h)
            available = t.ite(precedes(events[j], r), state, available);
        }
        if (available == empty) continue;
        Term candidate = t.select(available, r.object);
        Term stamp = t.extract(candidate, candidate.width() - 1, r.width);
        Term newer = t.ult(latest, stamp);
        ok = t.ite(newer, matches(t.extract(candidate, r.width - 1, 0)), ok);
        latest = t.ite(newer, stamp, latest);
      }
      require(r.guard, ok);
      continue;
    }
    // When every store agrees, only the existence of a preceding store
    // matters. A read with no such store must still match initialization.
    // In particular an uninitialized cell cannot supply an arbitrary value.
    if (cell.stores > 1 && cell.common && cell.common.width() == r.width) {
      Term initial = r.initialValue ? matches(r.initialValue) : t.boolean(false);
      if (!r.memory)
        if (auto it = initialByObj.find(r.object.id()); it != initialByObj.end())
          for (const Events::Initial *init : it->second)
            if (init->width == r.width)
              initial = t.lor(initial, matches(init->value));
      if (initial == matches(cell.common)) {
        require(r.guard, initial);
        continue;
      }
      Term written = t.boolean(false);
      for (size_t j : cell.accesses) {
        const auto &w = events[j];
        if (w.kind != Event::Write && w.kind != Event::RMW) continue;
        bool local = w.thread == r.thread;
        if (local && (j >= i || w.clock == r.clock)) continue;
        Term enabled = t.land(w.guard, alias(r, w));
        written = t.lor(written, local ? enabled : t.land(enabled, precedes(w, r)));
      }
      require(r.guard, t.ite(written, matches(cell.common), initial));
      continue;
    }
    // For each thread, keep the latest store known to run before the
    // read and to alias it. All earlier writes in that thread, and all
    // writes in the store's own prefix, are necessarily overwritten.
    Prefix last, overwritten;
    if (!ledger.edges.empty() && cell.stores > 1) {
      for (size_t j : cell.accesses) {
        const auto &w = events[j];
        if ((w.kind != Event::Write && w.kind != Event::RMW) ||
            !t.isTrue(alias(r, w)) || !ordered(j, i)) continue;
        if (t.entails(r.guard, w.guard) ||
            (w.thread != r.thread &&
             t.entails(events[past(i).at(w.thread)].guard, w.guard)))
          last[w.thread] = j;
      }
      for (auto [thread, j] : last)
        for (auto [other, index] : past(j))
          overwritten[other] = std::max(overwritten[other], index);
    }
    Term source = t.symbol("sc_source_" + std::to_string(i),
                           t.solver().mkBVSort(clockBits));
    Term choices = t.boolean(false);
    Term laterLocal = t.boolean(false);
    Term endedAfter = t.boolean(false);
    const llvm::SmallVector<size_t, 4> *ends = nullptr;
    size_t endIdx = 0;
    if (!regions.empty()) {
      if (auto it = atomicEnds.find(r.thread); it != atomicEnds.end()) {
        ends = &it->second;
        endIdx = std::lower_bound(ends->begin(), ends->end(), i) - ends->begin();
      }
    }
    for (size_t k = cell.accesses.size(); k-- > 0;) {
      size_t j = cell.accesses[k];
      while (ends && endIdx > 0 && (*ends)[endIdx - 1] > j)
        endedAfter = t.lor(endedAfter, events[(*ends)[--endIdx]].guard);
      const auto &w = events[j];
      if (&w == &r || (w.kind != Event::Write && w.kind != Event::RMW) || t.isFalse(alias(r, w)))
        continue;
      // Program order excludes future local sources. Of the preceding local
      // writes, only the last enabled aliasing one can source the read or supply the
      // strongest local lower bound on its source clock.
      bool local = w.thread == r.thread;
      if (local ? (j > i || w.clock == r.clock) : ordered(i, j)) continue;
      // laterLocal already masks older stores by this reader. Keep those
      // guards and the ordinary clock comparison on surviving foreign
      // stores, which avoids disturbing the solver on create-only inputs.
      if (auto it = last.find(w.thread); !local && it != last.end() && ordered(j, it->second))
        continue;
      if (auto it = overwritten.find(w.thread); it != overwritten.end() && j <= it->second)
        continue;
      Term enabled = t.land(w.guard, alias(r, w));
      if (local) {
        enabled = t.land(enabled, t.lnot(laterLocal));
        laterLocal = t.lor(laterLocal, t.land(w.guard, alias(r, w)));
        // A last local write inside an unclosed balanced region must supply
        // this observation: no foreign instruction can intervene. Keep the
        // ordinary SC constraints too; this entailed data equality avoids
        // rediscovering store forwarding through clock comparisons.
        require(t.land(r.guard, t.land(enabled,
                    t.land(inside[j], t.lnot(endedAfter)))), matches(w.value));
      }
      choices = t.lor(choices, t.land(enabled, t.land(t.eq(source, clock(w.clock)),
                                                     matches(w.value))));
      // No intervening write: every write preceding r is no later than its
      // source. This avoids cubic read/source/other-write enumeration.
      require(t.land(r.guard, t.land(enabled, local ? t.boolean(true) : precedes(w, r))),
              t.ule(clock(w.clock), source));
    }
    if (r.initialValue)
      choices = t.lor(choices, t.land(t.lnot(laterLocal),
          t.land(t.eq(source, t.bv(0, clockBits)), matches(r.initialValue))));
    if (!r.memory)
      if (auto it = initialByObj.find(r.object.id()); it != initialByObj.end())
        for (const Events::Initial *init : it->second)
          if (init->width == r.width)
            choices = t.lor(choices, t.land(t.lnot(laterLocal),
                t.land(t.eq(source, t.bv(0, clockBits)), matches(init->value))));
    require(r.guard, t.land(choices, t.ult(source, clock(r.clock))));
  }
}

ScheduleCoverage sequentiallyConsistent(encode::Terms &t, const Events &ledger) {
  encodeSC(t, ledger, {});
  // Rank compression preserves every order. No round or context cap.
  return ScheduleCoverage::Complete;
}

std::optional<size_t> serialEscapeJoin(encode::Terms &t, const Events &ledger) {
  const auto &events = ledger.events;
  if (!t.solver().supports(camada::SolverFeature::Timeouts))
    return std::nullopt;
  size_t join = events.size(), reads = 0, writes = 0;
  size_t loads = 0, stores = 0;
  bool symbolic = false;
  for (size_t i = 0; i < events.size(); ++i) {
    const auto &e = events[i];
    if (e.thread == 0 && e.kind == Event::Join && join == events.size())
      join = i;
    if (!e.memory) continue;
    if (e.kind != Event::Write && e.kind != Event::Read && e.kind != Event::RMW)
      return std::nullopt;
    if (!i || !events[i - 1].memory || events[i - 1].clock != e.clock) {
      loads += e.kind != Event::Write;
      stores += e.kind != Event::Read;
    }
    reads += e.kind != Event::Write;
    writes += e.kind != Event::Read;
    symbolic |= !t.constant(e.object);
  }
  // Only speculate on large symbolic byte classes when whole transfers
  // fit the pair budget used by the regular encoding.
  if (!symbolic || !reads || writes <= MaxPairs / reads || join == events.size() ||
      !loads || stores > MaxPairs / loads)
    return std::nullopt;
  return join;
}

bool serialEscape(encode::Terms &t, const Events &ledger, size_t join,
                  const std::vector<Term> &invalid) {
  const auto &events = ledger.events;
  Term bad = t.boolean(false);
  for (Term violation : invalid)
    bad = t.lor(bad, violation);
  if (t.isFalse(bad)) return false;

  // Run main up to the first join, each worker in turn, then the rest
  // of main. Keep every clock, synchronization event and ordering edge.
  while (join && events[join - 1].clock == events[join].clock)
    --join;
  std::vector<size_t> order(events.size());
  std::iota(order.begin(), order.end(), 0);
  auto rank = [&](size_t i) {
    return !events[i].thread && i >= join ? std::numeric_limits<unsigned>::max() : events[i].thread;
  };
  std::stable_sort(order.begin(), order.end(),
                   [&](size_t a, size_t b) { return rank(a) < rank(b); });

  auto mark = t.markConstraints();
  auto restore = llvm::scope_exit([&] { t.rollbackConstraints(mark); });
  encodeSC(t, ledger, events[join].clock);

  // Restrict the probe to aligned, whole-cell transfers. Partial overlaps
  // are excluded by constraints, even for symbolic addresses. Every read
  // observes the last enabled matching write or its initial value.
  std::vector<Event> prior;
  for (size_t i = 0, end; i < order.size(); i = end) {
    end = i + 1;
    auto e = events[order[i]];
    if (i && rank(order[i - 1]) != rank(order[i]))
      t.addConstraint(t.ult(events[order[i - 1]].clock, e.clock));
    if (!e.memory) continue;
    while (end < order.size() && events[order[end]].clock == e.clock &&
           events[order[end]].memory)
      ++end;
    size_t bytes = end - i;
    if (!std::has_single_bit(bytes) || e.object.width() <= 32 ||
        !e.width || e.value.width() != e.width)
      return false;
    unsigned low = std::countr_zero(bytes);
    if (low)
      t.addConstraint(t.lor(t.lnot(e.guard),
          t.eq(t.extract(e.object, low - 1, 0), t.bv(0, low))));
    for (size_t j = i + 1; j < end; ++j) {
      const auto &b = events[order[j]];
      if (b.kind != e.kind || b.guard != e.guard || b.width != e.width ||
          bool(b.readValue) != bool(e.readValue) || b.value.width() != b.width ||
          bool(b.initialValue) != bool(e.initialValue) ||
          t.advancePointer(e.object, t.bv(j - i, e.object.width() - 32)) != b.object)
        return false;
      e.value = t.concat(b.value, e.value);
      if (e.initialValue) e.initialValue = t.concat(b.initialValue, e.initialValue);
      if (e.readValue) e.readValue = t.concat(b.readValue, e.readValue);
    }
    if (e.kind != Event::Write) {
      if (!e.initialValue) return false;
      Term value = e.initialValue;
      for (const auto &w : prior) {
        if (w.clock == e.clock) continue;
        if (w.width != e.width || w.object.width() != e.object.width()) return false;
        if (w.value.width() != e.value.width()) {
          unsigned cut = std::countr_zero(std::max(w.value.width(), e.value.width()) / e.width);
          unsigned high = e.object.width() - 1;
          Term same = t.eq(t.extract(w.object, high, cut), t.extract(e.object, high, cut));
          t.addConstraint(t.lnot(t.land(t.land(w.guard, e.guard), same)));
        } else {
          value = t.ite(t.land(w.guard, t.eq(w.object, e.object)), w.value, value);
        }
      }
      Term observed = e.kind == Event::RMW ? e.readValue : e.value;
      t.addConstraint(t.lor(t.lnot(e.guard), t.eq(observed, value)));
    }
    if (e.kind != Event::Read) prior.push_back(e);
  }
  // Bound the cost of a miss. Only a confirmed SAT model can reject
  // admission here. Always retry the complete encoding on timeout.
  if (!t.solver().setTimeout(15000)) return false;
  auto reset = llvm::scope_exit([&] { t.solver().setTimeout(0); });
  auto result = t.solver().checkSatAssuming({t.queryTerm(bad)});
  return encode::checked(t.solver(), result) == camada::CheckResult::SAT;
}
} // namespace vereda::concurrency
