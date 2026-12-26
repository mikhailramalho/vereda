// Stage concurrency: SC read-from via source clocks or per-thread memory snapshots.
#include "concurrency/events.h"
#include "util/unsupported.h"
#include <algorithm>
#include <bit>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace vereda::concurrency {
ScheduleCoverage sequentiallyConsistent(encode::Terms &t, const Events &ledger) {
  auto events = ledger.events;
  // Cut every concrete access at every access boundary. Between cuts the
  // same instructions touch every byte, so one latest source suffices for
  // the entire span. Symbolic addresses can introduce cuts anywhere.
  std::unordered_set<const void *> starts, ends;
  // Complete points-to regions are disjoint. A symbolic index only
  // prevents cutting its own region. An unknown region can alias all.
  std::unordered_set<const void *> symbolic;
  bool unknown = false;
  for (const auto &e : events) {
    if (!e.memory) continue;
    unknown |= !e.region;
    if (!t.constant(e.object))
      symbolic.insert(e.region);
  }
  auto concrete = [&](const Event &e) {
    return symbolic.empty() || (!unknown && !symbolic.contains(e.region));
  };
  auto sameAccess = [](const Event &a, const Event &b) {
    return a.memory && b.memory && !b.startsAccess && a.clock == b.clock && a.region == b.region;
  };
  for (size_t i = 0; i < events.size(); ++i) {
    const auto &e = events[i];
    if (!e.memory || !concrete(e)) continue;
    if (!i || !sameAccess(events[i - 1], e))
      starts.insert(e.object.id());
    if (i + 1 == events.size() || !sameAccess(e, events[i + 1]))
      ends.insert(e.object.id());
  }
  // Keep the original clocks and indices even across cuts. Only the
  // read-from choices split, never the load, store or RMW itself.
  if (!starts.empty())
    for (size_t begin = 0; begin < events.size();) {
      if (!events[begin].memory || !concrete(events[begin])) { ++begin; continue; }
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
  struct Clock { size_t first, slot; };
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
    if (!chain.clocks.empty() && events[chain.clocks.back().first].clock == e.clock) continue;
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
    chain.clocks.push_back({i, slot});
  }
  size_t slots = 0;
  for (const auto &chain : clocks) slots += chain.longest;
  const unsigned rankBits = std::max(1u, unsigned(std::bit_width(count)));
  const unsigned slotBits = slots ? std::bit_width(slots - 1) : 0;
  const unsigned clockBits = rankBits + slotBits;
  // Zero denotes initialization and UINT64_MAX denotes the final state.
  if (clockBits >= 64)
    throw Unsupported("SC clock too wide for slot and rank");
  std::vector<Term> rankOf(events.size()), clockOf(events.size());
  size_t index = 0, base = 0;
  for (const auto &chain : clocks) {
    size_t foreign = count - chain.steps, ordinal = 0;
    unsigned bits = std::bit_width(foreign);
    Term previous, rank;
    for (auto [first, slot] : chain.clocks) {
      if (!slot) {
        Term gap = bits ? t.symbol("sc_gap_" + std::to_string(index++), t.solver().mkBVSort(bits))
                        : t.bv(0, rankBits);
        if (previous)
          t.addConstraint(t.ule(previous, gap));
        previous = gap;
        Term offset = bits ? t.zext(gap, rankBits - bits) : gap;
        rank = t.add(t.bv(++ordinal, rankBits), offset);
      }
      Term clock = slotBits ? t.concat(rank, t.bv(base + slot, slotBits)) : rank;
      rankOf[first] = rank;
      clockOf[first] = clock;
      t.addConstraint(t.eq(events[first].clock, t.zext(clock, 64 - clockBits)));
    }
    base += chain.longest;
    if (bits && previous)
      t.addConstraint(t.ule(previous, t.bv(foreign, bits)));
  }
  // Keep the public 64-bit clock definitions for prefix checks and replay.
  // SC uses the narrow terms directly, shared by every byte of an instruction.
  std::vector<size_t> firstOf(clocks.size());
  for (size_t i = 0; i < events.size(); ++i) {
    auto &first = firstOf[events[i].thread];
    if (rankOf[i])
      first = i;
    else {
      rankOf[i] = rankOf[first];
      clockOf[i] = clockOf[first];
    }
  }
  auto earlierRank = [&](unsigned from, Term rank, size_t to) {
    return from < events[to].thread ? t.ule(rank, rankOf[to]) : t.ult(rank, rankOf[to]);
  };
  auto precedes = [&](size_t a, size_t b) {
    // Slot ranges break rank ties between threads. Within a collapsed
    // section the slots of a single thread can also differ.
    if (events[a].thread == events[b].thread)
      return t.ult(clockOf[a], clockOf[b]);
    return earlierRank(events[a].thread, rankOf[a], b);
  };
  // After cutting, concrete spans are either identical or disjoint. A
  // symbolic region keeps its bytes in a single conservative alias class. Opaque
  // synchronization identities always use their own exact namespace.
  struct Cell {
    std::vector<size_t> writes;
    size_t first = SIZE_MAX, last = 0, reads = 0, symbolicReads = 0;
    bool shared = false;
    Term written, value, common;
    bool uniform = true;
  };
  std::unordered_map<const void *, Cell> memory, regionsByAddress, sync;
  std::vector<Cell *> cells(events.size());
  auto cellFor = [&](const Event &e) -> Cell & {
    if (!e.memory) return sync[e.object.id()];
    if (concrete(e)) return memory[e.object.id()];
    return regionsByAddress[unknown ? nullptr : e.region];
  };
  for (size_t i = 0; i < events.size(); ++i) {
    const auto &e = events[i];
    if (e.kind != Event::Read && e.kind != Event::Write && e.kind != Event::RMW && e.kind != Event::AtomicGate)
      continue;
    auto &cell = cellFor(e);
    if (cell.first == SIZE_MAX) {
      cell.first = i;
      cell.shared = e.memory && !concrete(e);
    } else {
      const auto &first = events[cell.first];
      if (e.memory && (e.width != first.width || e.object.width() != first.object.width()))
        cell.uniform = false;
      // Events at the same instruction clock cannot forward to each other.
      if (first.thread != e.thread || first.width != e.width ||
          events[cell.last].clock == e.clock)
        cell.shared = true;
    }
    if (e.kind == Event::Write || e.kind == Event::RMW) {
      if (cell.writes.empty())
        cell.common = e.value;
      else if (cell.common != e.value)
        cell.common = {};
      cell.writes.push_back(i);
    }
    if (e.kind != Event::Write) {
      ++cell.reads;
      if (e.memory && !concrete(e) && !t.constant(e.object)) ++cell.symbolicReads;
    }
    cells[i] = &cell;
    cell.last = i;
  }
  std::vector<std::vector<Events::Edge>> incoming(clocks.size());
  std::vector<size_t> representative(events.size(), events.size());
  for (auto edge : ledger.edges) {
    const auto &a = events[edge.from], &b = events[edge.to];
    if (!edge.guard) edge.guard = b.guard;
    require(edge.guard, a.guard);
    require(edge.guard, precedes(edge.from, edge.to));
    incoming[b.thread].push_back(edge);
    representative[edge.to] = edge.to;
  }
  // A later guard may force a read to differ from initialization.
  // If only one store can do that, the guard forces that store to run
  // before the read. Install these edges before computing any prefix,
  // so a relay through another thread sees the same transitive order
  // regardless of the order in which threads were collected.
  {
    // Reassemble the low byte of each lane just as a scalar load does.
    // A mismatch in this projection implies unequal complete values.
    auto data = [&](Term value, unsigned lane) {
      if (lane < 8 || value.width() % lane) return value;
      Term result = t.extract(value, 7, 0);
      for (unsigned bit = lane; bit < value.width(); bit += lane)
        result = t.concat(t.extract(value, bit + 7, bit), result);
      return result;
    };
    struct Observation { size_t read, write; Term covered; };
    using Index = llvm::DenseMap<const void *, llvm::SmallVector<Observation, 1>>;
    Index mismatch, equal;
    for (size_t i = 0; i < events.size(); ++i) {
      const auto &r = events[i];
      if (r.kind != Event::Read || !r.memory || !concrete(r) || !r.initialValue ||
          !cells[i]->shared) continue;
      size_t writer = events.size();
      for (size_t j : cells[i]->writes) {
        const auto &w = events[j];
        if (w.width != r.width || w.value == r.initialValue ||
            (w.thread == r.thread && j >= i)) continue;
        if (writer != events.size()) {
          writer = events.size();
          break;
        }
        writer = j;
      }
      if (writer == events.size() || events[writer].thread == r.thread) continue;
      unsigned lane = ledger.events[i].width;
      Term initial = data(r.initialValue, lane), value = data(r.value, lane);
      Term written = data(events[writer].value, lane);
      mismatch[t.eq(value, initial).id()].push_back({i, writer, {}});
      if (t.isFalse(t.eq(written, initial)))
        equal[t.eq(value, written).id()].push_back({i, writer, {}});
    }
    for (size_t j = 0; !mismatch.empty() && j < events.size(); ++j) {
      const auto &dest = events[j];
      if (!dest.memory || dest.kind == Event::Local) continue;
      if (j && events[j - 1].memory && events[j - 1].thread == dest.thread &&
          events[j - 1].guard == dest.guard) continue;
      t.truths(dest.guard, true, [&](Term atom, bool holds) {
        auto &index = holds ? equal : mismatch;
        auto found = index.find(atom.id());
        if (found == index.end()) return;
        for (auto &[read, write, covered] : found->second) {
          const auto &r = events[read];
          if (j <= read || dest.thread != r.thread || r.clock == dest.clock ||
              (covered && t.entails(dest.guard, covered)) ||
              !t.entails(dest.guard, r.guard)) continue;
          // Keep the implication in the solver even if prefix pruning
          // removes the comparison which originally forced it.
          require(dest.guard, events[write].guard);
          require(dest.guard, precedes(write, read));
          incoming[dest.thread].push_back({write, j, dest.guard});
          representative[j] = j;
          covered = dest.guard;
        }
      });
    }
  }
  // A new continuation can only narrow its parent guard. Reuse the
  // preceding prefix if it is implied and all its edges were unconditional
  // at their destinations. A conditional join can become provable under
  // the stronger guard, so retain the full scan in that case.
  std::vector<size_t> previous(clocks.size(), events.size());
  std::vector<size_t> parent(events.size(), events.size());
  std::vector<size_t> conditional(clocks.size(), events.size());
  std::vector<Term> lastGuard(clocks.size());
  for (auto &edges : incoming) {
    std::sort(edges.begin(), edges.end(), [](const auto &a, const auto &b) { return a.to < b.to; });
    for (const auto &edge : edges)
      if (!t.entailsFast(events[edge.to].guard, edge.guard)) {
        conditional[events[edge.to].thread] = edge.to;
        break;
      }
  }
  for (size_t i = 0; i < events.size(); ++i) {
    const auto &e = events[i];
    auto &prev = previous[e.thread];
    auto &limit = conditional[e.thread];
    const auto &edges = incoming[e.thread];
    bool prior = !edges.empty() && edges.front().to < i;
    bool same = prev != events.size() && events[prev].guard == e.guard;
    // Implications compose along a chain of fresh sc_continue cuts.
    // After a branch drops an earlier guard, a later destination can
    // establish it afresh. Only equal guards may share that prefix.
    if (!same && !(prior && prev < limit && t.entailsFast(e.guard, lastGuard[e.thread]))) {
      if (prior) limit = 0;
      prev = i;
    } else if (representative[i] == i) {
      parent[i] = prev;
      prev = i;
    }
    representative[i] = prev;
    lastGuard[e.thread] = e.guard;
  }
  // Exclusive upper bounds allow event zero as a predecessor. Grow
  // only through the highest thread actually present in the prefix.
  struct Prefix {
    llvm::SmallVector<size_t, 4> end;
    size_t limit(unsigned thread) const { return thread < end.size() ? end[thread] : 0; }
    void include(unsigned thread, size_t index) {
      if (thread >= end.size()) end.resize(thread + 1);
      end[thread] = std::max(end[thread], index + 1);
    }
    void merge(const Prefix &other) {
      if (end.size() < other.end.size()) end.resize(other.end.size());
      for (size_t i = 0; i < other.end.size(); ++i)
        end[i] = std::max(end[i], other.end[i]);
    }
  };
  std::vector<std::unique_ptr<Prefix>> prefixes(events.size());
  auto past = [&](size_t i) -> const Prefix & {
    size_t root = representative[i];
    if (prefixes[root]) return *prefixes[root];
    // An applicable edge forces both the source clock and its guard.
    // Finish that source's prefix once before merging it. A cycle can
    // only be reached under an infeasible guard (strict clock order).
    struct Frame { size_t event, next; };
    llvm::SmallVector<Frame, 8> todo;
    auto push = [&](size_t j) {
      prefixes[j] = std::make_unique<Prefix>();
      const auto &edges = incoming[events[j].thread];
      auto end = std::upper_bound(edges.begin(), edges.end(), j,
                                  [](size_t i, const auto &e) { return i < e.to; });
      todo.push_back({j, size_t(end - edges.begin())});
    };
    push(root);
    while (!todo.empty()) {
      auto &[j, next] = todo.back();
      const auto &edges = incoming[events[j].thread];
      if (!next || (parent[j] != events.size() && edges[next - 1].to <= parent[j])) {
        if (parent[j] != events.size()) {
          if (!prefixes[parent[j]]) {
            push(parent[j]);
            continue;
          }
          prefixes[j]->merge(*prefixes[parent[j]]);
        }
        todo.pop_back();
        continue;
      }
      const auto &edge = edges[next - 1];
      if (t.entails(events[j].guard, edge.guard)) {
        size_t source = representative[edge.from];
        if (!prefixes[source]) {
          push(source);
          continue;
        }
        prefixes[j]->include(events[edge.from].thread, edge.from);
        prefixes[j]->merge(*prefixes[source]);
      }
      --next;
    }
    return *prefixes[root];
  };
  auto ordered = [&](size_t a, size_t b) {
    if (events[a].thread == events[b].thread)
      return a < b && events[a].clock != events[b].clock;
    return a < past(b).limit(events[a].thread);
  };
  // A balanced outer begin excludes every other thread until its first
  // enabled outer end. An open prefix has no such end and keeps excluding
  // other threads. Scan backwards so each begin sees precisely the later
  // ends of its thread; balance guarantees the first enabled one closes it.
  // Using any later enabled end is equivalent: program order puts the first
  // closing end before it. No constraint requires a region to complete.
  std::vector<size_t> regions;
  std::vector<Term> inside(events.size(), t.boolean(false));
  std::vector<Term> open(clocks.size(), t.boolean(false));
  for (size_t i = 0; i < events.size(); ++i) {
    const auto &e = events[i];
    if (e.kind == Event::AtomicBegin || e.kind == Event::AtomicEnd)
      regions.push_back(i);
    inside[i] = open[e.thread];
    if (e.kind == Event::AtomicBegin)
      open[e.thread] = t.lor(open[e.thread], e.guard);
    if (e.kind == Event::AtomicEnd)
      open[e.thread] = t.land(open[e.thread], t.lnot(e.guard));
  }
  // Paired outer regions in certified slots cannot be interleaved.
  // A stopped prefix still holds the exclusion past its last slot. For
  // each foreign thread it suffices to exclude its last enabled clock,
  // including a later guarded byte sharing an instruction clock.
  bool paired = !regions.empty() && regions.size() % 2 == 0 && !ledger.sections.empty();
  for (size_t k = 0; paired && k < regions.size(); k += 2) {
    size_t a = regions[k], b = regions[k + 1];
    paired = events[a].kind == Event::AtomicBegin && events[b].kind == Event::AtomicEnd &&
             events[a].thread == events[b].thread && rankOf[a] == rankOf[b] &&
             events[a].clock != events[b].clock && t.entails(events[b].guard, events[a].guard);
  }
  if (paired) {
    std::vector<Term> last(clocks.size(), t.bv(0, rankBits));
    for (size_t i = 0; i < events.size(); ++i) {
      const auto &e = events[i];
      if (i && e.clock == events[i - 1].clock && e.guard == events[i - 1].guard) continue;
      last[e.thread] = t.ite(e.guard, rankOf[i], last[e.thread]);
    }
    for (size_t k = 0; k < regions.size(); k += 2) {
      size_t a = regions[k], b = regions[k + 1];
      Term stopped = t.land(events[a].guard, t.lnot(events[b].guard));
      for (size_t thread = 0; thread < clocks.size(); ++thread)
        if (thread != events[a].thread)
          require(stopped, earlierRank(thread, last[thread], a));
    }
  } else if (!regions.empty()) {
    // Even uncoalesced bytes have identical exclusions when their thread,
    // clock and guard agree. Their read-from choices remain independent.
    using Exclusions = std::unordered_map<const void *, std::unordered_set<const void *>>;
    std::vector<Exclusions> checked(clocks.size());
    for (size_t i = 0; i < events.size(); ++i) {
      const auto &e = events[i];
      if (!checked[e.thread][e.clock.id()].insert(e.guard.id()).second) continue;
      std::vector<Term> ended(clocks.size(), t.boolean(false));
      for (auto it = regions.rbegin(); it != regions.rend(); ++it) {
        const auto &region = events[*it];
        if (region.thread == e.thread) continue;
        // Every use is guarded by both events. Lifecycle order therefore
        // suffices even for conditional starts and successful joins.
        if (ordered(i, *it)) continue;
        auto &closed = ended[region.thread];
        if (t.isTrue(closed)) continue;
        bool earlier = ordered(*it, i);
        if (region.kind == Event::AtomicEnd)
          closed = t.lor(closed, earlier ? region.guard
                                        : t.land(region.guard, precedes(*it, i)));
        else
          require(t.land(region.guard, e.guard),
                  earlier ? closed : t.lor(precedes(i, *it), closed));
      }
    }
  }
  auto alias = [&](const Event &a, const Event &b) {
    if (a.memory != b.memory || a.width != b.width) return t.boolean(false);
    return a.memory ? t.eq(a.object, b.object) : t.boolean(a.object == b.object);
  };
  // If a foreign read observes a write, it must precede every later
  // enabled write to that address. No foreign clock fits between two
  // slots of a certified mutex section, or between a balanced begin
  // and its first enabled end. Keep both writes for local observations.
  std::vector<bool> hidden;
  if (!regions.empty() || !ledger.sections.empty()) {
    hidden.resize(events.size());
    // The prefix may stop before the replacement. In that case the
    // reader cannot follow the first write unless some end ran, so
    // it suffices for every possible end to imply the replacement.
    std::vector<size_t> nextEnd(clocks.size(), events.size());
    std::vector<Term> closes(clocks.size(), t.boolean(false));
    llvm::DenseMap<std::pair<Cell *, unsigned>, size_t> nextWrite;
    for (size_t j = events.size(); j-- > 0;) {
      const auto &w = events[j];
      if (w.kind == Event::AtomicEnd) {
        nextEnd[w.thread] = j;
        closes[w.thread] = t.lor(w.guard, closes[w.thread]);
      }
      if (!w.memory || (w.kind != Event::Write && w.kind != Event::RMW)) continue;
      auto [it, first] = nextWrite.try_emplace(std::pair{cells[j], w.thread}, j);
      if (first) continue;
      size_t k = std::exchange(it->second, j);
      const auto &later = events[k];
      if (later.clock == w.clock ||
          later.object != w.object || later.width != w.width) continue;
      if (rankOf[j] == rankOf[k])
        hidden[j] = t.entails(w.guard, later.guard);
      if (!hidden[j] && k < nextEnd[w.thread] && t.entails(w.guard, inside[j]))
        hidden[j] = t.entails(closes[w.thread], later.guard) ||
                    t.entails(w.guard, later.guard);
    }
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
  // A pair of concrete addresses folds immediately. Estimate the remaining
  // address comparisons against the snapshot terms built below, including
  // one prefix choice per writing instruction for each read.
  // Charge local prefixes too as a conservative upper bound. Each
  // disjoint symbolic region can use its own snapshot representation.
  struct Writer {
    std::vector<Snapshot> snapshots;
    size_t localPrefix = 0;
  };
  struct History {
    Term empty;
    std::vector<Writer> writers;
  };
  std::unordered_map<const Cell *, History> histories;
  for (size_t i = 0; !symbolic.empty() && i < events.size(); ++i) {
    if (!cells[i] || !events[i].memory || concrete(events[i]) || cells[i]->first != i) continue;
    const auto &cell = *cells[i];
    if (!cell.reads || cell.common || !cell.uniform) continue;
    llvm::SmallDenseMap<unsigned, Term, 4> lastClock;
    size_t snapshots = 0, symbolicWrites = 0;
    for (size_t j : cell.writes) {
      const auto &w = events[j];
      if (!t.constant(w.object)) ++symbolicWrites;
      auto &last = lastClock[w.thread];
      if (last != w.clock) {
        ++snapshots;
        last = w.clock;
      }
    }
    size_t pairs = cell.symbolicReads * cell.writes.size() +
                   (cell.reads - cell.symbolicReads) * symbolicWrites;
    // Each write concatenates the stamp, stores the byte and guards the
    // result. Each writer lookup selects, extracts the stamp and value,
    // compares stamps and updates both the match and the latest stamp.
    constexpr size_t writeTerms = 3, lookupTerms = 6;
    size_t cost = writeTerms * cell.writes.size() +
                  cell.reads * (snapshots + lookupTerms * lastClock.size());
    if (pairs <= cost) continue;
    auto &history = histories[&cell];
    const auto &first = events[cell.first];
    history.empty = t.constArray(t.solver().mkBVSort(first.object.width()),
                                 t.bv(0, clockBits + first.width));
    // Allocate only active writers, keeping the original thread order.
    llvm::SmallVector<unsigned, 4> threads;
    for (const auto &entry : lastClock) threads.push_back(entry.first);
    llvm::sort(threads);
    history.writers.resize(threads.size());
    for (size_t j : cell.writes) {
      const auto &w = events[j];
      auto slot = llvm::lower_bound(threads, w.thread) - threads.begin();
      auto &h = history.writers[slot].snapshots;
      Term before = h.empty() ? history.empty : h.back().state;
      Term entry = t.concat(clockOf[j], w.value);
      Term after = t.ite(w.guard, t.store(before, w.object, entry), before);
      if (!h.empty() && events[h.back().index].clock == w.clock)
        h.back().state = after;
      else
        h.push_back({j, after});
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
  struct AliasEntry {
    size_t reader = SIZE_MAX;
    Term value;
  };
  std::vector<AliasEntry> aliases;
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
    if (auto it = histories.find(&cell); it != histories.end()) {
      auto &history = it->second;
      Term empty = history.empty;
      // The strictly increasing clocks within one thread make its visible
      // writes a prefix. Take the newest byte across the visible prefixes.
      // A read-modify-write must observe the state before its whole clock.
      Term latest = t.bv(0, clockBits);
      Term ok = r.initialValue ? matches(r.initialValue) : t.boolean(false);
      for (auto &writer : history.writers) {
        const auto &h = writer.snapshots;
        Term available = empty;
        if (events[h.front().index].thread == r.thread) {
          // Reads advance in ledger order. Keep the first snapshot not
          // yet visible, excluding all writes at this instruction's clock.
          auto &next = writer.localPrefix;
          while (next < h.size() && h[next].index < i &&
                 events[h[next].index].clock != r.clock)
            ++next;
          if (next) available = h[next - 1].state;
        } else {
          for (const auto &[j, state] : h) {
            // Only the reader guard is assumed. A reverse ordering needs
            // the writer guard too, since a snapshot includes prior stores.
            if (ordered(j, i))
              available = state;
            else if (!ordered(i, j) || !t.entails(r.guard, events[j].guard))
              available = t.ite(precedes(j, i), state, available);
          }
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
    auto initialMatch = [&] {
      Term initial = r.initialValue ? matches(r.initialValue) : t.boolean(false);
      if (!r.memory)
        if (auto it = initialByObj.find(r.object.id()); it != initialByObj.end())
          for (const Events::Initial *init : it->second)
            if (init->width == r.width)
              initial = t.lor(initial, matches(init->value));
      return initial;
    };
    if (cell.common && cell.common.width() == r.width) {
      Term initial = initialMatch();
      if (initial == matches(cell.common)) {
        require(r.guard, initial);
        continue;
      }
      Term written = t.boolean(false);
      for (size_t j : cell.writes) {
        const auto &w = events[j];
        bool local = w.thread == r.thread;
        if (local ? (j >= i || w.clock == r.clock) : ordered(i, j)) continue;
        Term enabled = t.land(w.guard, alias(r, w));
        written = t.lor(written, ordered(j, i) ? enabled : t.land(enabled, precedes(j, i)));
      }
      require(r.guard, t.ite(written, matches(cell.common), initial));
      continue;
    }
    // For each thread, keep the latest store known to run before the
    // read and to alias it, even a cell's only store. All earlier writes in
    // that thread, and all writes in the store's own prefix, are necessarily
    // overwritten.
    auto aliasesRead = [&](size_t j) {
      if (aliases.empty())
        aliases.resize(events.size());
      auto &entry = aliases[j];
      if (entry.reader != i) {
        entry.reader = i;
        entry.value = alias(r, events[j]);
      }
      return entry.value;
    };
    Prefix last, overwritten;
    if (!ledger.edges.empty() && !cell.writes.empty()) {
      for (size_t j : cell.writes) {
        const auto &w = events[j];
        if (!t.isTrue(aliasesRead(j)) || !ordered(j, i)) continue;
        if (t.entails(r.guard, w.guard) ||
            (w.thread != r.thread &&
             t.entails(events[past(i).limit(w.thread) - 1].guard, w.guard)))
          last.include(w.thread, j);
      }
      for (size_t end : last.end)
        if (end) overwritten.merge(past(end - 1));
    }
    // Collect the stores that can source this read, as the choices below
    // do. When program and lifecycle order put all of them before the read,
    // in one sequence, the read observes the last enabled aliasing one, or
    // the initial value, without a source clock. Stores of one instruction
    // share a clock; their order does not matter if their bytes differ.
    llvm::SmallVector<size_t, 8> sources, local;
    for (size_t j : cell.writes) {
      const auto &w = events[j];
      if (&w == &r || t.isFalse(w.guard) || t.isFalse(aliasesRead(j)))
        continue;
      bool same = w.thread == r.thread;
      if (!same && !hidden.empty() && hidden[j]) continue;
      if (same ? (j > i || w.clock == r.clock) : ordered(i, j)) continue;
      if (size_t end = last.limit(w.thread); end && ordered(j, end - 1)) continue;
      if (j < overwritten.limit(w.thread))
        continue;
      (same ? local : sources).push_back(j);
    }
    // A certified section leaves no foreign slot between a local write
    // and this read. The last surviving local store must actually run and
    // alias the complete span. Same-clock alternatives need the full rule.
    if (r.memory && !local.empty() && !ledger.sections.empty()) {
      size_t j = local.back();
      const auto &w = events[j];
      if (rankOf[j] == rankOf[i] && t.isTrue(aliasesRead(j)) &&
          (local.size() == 1 || events[local[local.size() - 2]].clock != w.clock) &&
          t.entails(r.guard, w.guard)) {
        require(r.guard, matches(w.value));
        continue;
      }
    }
    bool sequence = r.memory && all_of(sources, [&](size_t j) { return ordered(j, i); });
    sources.append(local);
    // ordered(a, b) holds under b's guard. Chaining adjacent pairs
    // would assume that every intermediate store ran. Instead each new
    // store must follow the last clock of every earlier writer thread.
    // Program order covers that thread's older clocks even if disabled.
    llvm::SmallVector<size_t, 4> priorWriters;
    for (size_t k = 0; sequence && k < sources.size(); ++k) {
      size_t j = sources[k];
      const auto &w = events[j];
      bool seen = false;
      for (size_t &earlier : priorWriters) {
        const auto &a = events[earlier];
        bool same = a.thread == w.thread;
        if (!ordered(earlier, j) &&
            !(same && a.clock == w.clock && t.isFalse(alias(a, w)))) {
          sequence = false;
          break;
        }
        if (same) {
          earlier = j;
          seen = true;
        }
      }
      if (!seen) priorWriters.push_back(j);
    }
    // With at most one possible writer there is no intervening write.
    // For an unordered writer, its clock decides between it and initialization.
    if (sequence || sources.size() <= 1) {
      Term ok = initialMatch();
      for (size_t j : sources) {
        Term enabled = t.land(events[j].guard, aliasesRead(j));
        if (!sequence && !ordered(j, i))
          enabled = t.land(enabled, precedes(j, i));
        ok = t.ite(enabled, matches(events[j].value), ok);
      }
      require(r.guard, ok);
      continue;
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
    // Local candidates form the tail, in program order. Scan it
    // backwards so each enabled write masks all older local candidates.
    for (size_t k = sources.size(); k-- > 0;) {
      size_t j = sources[k];
      const auto &w = events[j];
      bool local = w.thread == r.thread;
      while (local && ends && endIdx > 0 && (*ends)[endIdx - 1] > j)
        endedAfter = t.lor(endedAfter, events[(*ends)[--endIdx]].guard);
      Term enabled = t.land(w.guard, aliasesRead(j));
      if (local) {
        enabled = t.land(enabled, t.lnot(laterLocal));
        laterLocal = t.lor(laterLocal, t.land(w.guard, aliasesRead(j)));
        // A last local write inside an unclosed balanced region must supply
        // this observation: no foreign instruction can intervene. Keep the
        // ordinary SC constraints too; this entailed data equality avoids
        // rediscovering store forwarding through clock comparisons.
        require(t.land(r.guard, t.land(enabled,
                    t.land(inside[j], t.lnot(endedAfter)))), matches(w.value));
      }
      choices = t.lor(choices, t.land(enabled, t.land(t.eq(source, clockOf[j]),
                                                     matches(w.value))));
      // No intervening write: every write preceding r is no later than its
      // source. This avoids cubic read/source/other-write enumeration.
      // Lifecycle order is conditional on r.guard, retained here.
      Term prior = ordered(j, i) ? enabled : t.land(enabled, precedes(j, i));
      require(t.land(r.guard, prior), t.ule(clockOf[j], source));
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
    require(r.guard, t.land(choices, t.ult(source, clockOf[i])));
  }
  // Rank compression above preserves every order. No round or context cap.
  return ScheduleCoverage::Complete;
}
} // namespace vereda::concurrency
