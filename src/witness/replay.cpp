#include "witness/replay.h"
#include <algorithm>
#include <map>

using namespace llvm;

namespace vereda::witness {

using walker::Step;

// Threaded steps share a clock within an event. Preserve walk order
// on ties and keep the unclocked prefix before the first event. A
// sequential summary always travels with its complete template.
struct TraceOrder {
  struct Timed {
    size_t index;
    const APInt *clock;
    const walker::SummaryTrace *summary;
  };
  const walker::Trace &trace;
  std::vector<Timed> sorted;

  TraceOrder(solver::Model &model, const walker::Trace &trace) : trace(trace) {
    if (!trace.clock)
      return;
    sorted.reserve(trace.size());
    const auto &ranges = trace.summaryRanges();
    size_t r = 0;
    for (size_t i = 0; i < trace.size();) {
      auto *summary = r < ranges.size() && ranges[r].begin == i ? &ranges[r++] : nullptr;
      size_t end = summary ? summary->end : i + 1;
      auto *clock = trace[i].clock ? model.value(trace[i].clock) : nullptr;
      for (; i < end; ++i)
        sorted.push_back({i, clock, summary});
    }
    std::stable_sort(sorted.begin(), sorted.end(), [](const Timed &a, const Timed &b) {
      return a.clock && b.clock ? a.clock->ult(*b.clock) : !a.clock && b.clock;
    });
  }

  size_t index(size_t pos) const { return sorted.empty() ? pos : sorted[pos].index; }
  const walker::SummaryTrace *range(size_t pos, size_t &r) const {
    if (!sorted.empty())
      return sorted[pos].summary;
    const auto &ranges = trace.summaryRanges();
    return r < ranges.size() && ranges[r].begin == pos ? &ranges[r++] : nullptr;
  }
};

ReplayResult replayTrace(solver::Model &model, const walker::Trace &trace,
                         const checks::Checks &checks, size_t violated,
                         ReplayVisitor visitor) {
  TraceOrder order(model, trace);
  ReplayResult result;
  bool select = visitor.kind == ReplayVisitor::FirstViolation;
  bool witness = visitor.kind == ReplayVisitor::Witness;
  bool states = visitor.kind == ReplayVisitor::States;

  auto wanted = [&](const Step &step) {
    if (step.kind == Step::Check) {
      if (step.check == violated)
        return true;
      if (!select)
        return false;
      // A deferred leak's step records arrival, its claim the exit graph.
      // Ignore base candidates and keep unwinding in its own phase.
      const auto &c = checks[step.check];
      return c.baseCandidate == SIZE_MAX && c.isUnwinding() == checks[violated].isUnwinding() &&
             model.reaches(c.violated);
    }
    if (select || result.barrier)
      return false;
    if (step.kind == Step::ScalarSummary)
      return true;
    return step.kind == Step::Call || step.kind == Step::Branch ? witness : states;
  };
  auto visit = [&](const Step &original, const Step &step) {
    auto *reached = model.value(step.guard);
    if (step.kind == Step::ScalarSummary) {
      if (!reached || !reached->isZero()) {
        result.barrier = &original;
        if (!states)
          return true;
        // A diagnostic still needs the violating thread after the gap.
        visitor.visit(step);
      }
    } else if (!reached) {
      if (visitor.omit)
        visitor.omit(step, "cannot recover path guard");
    } else if (reached->isOne()) {
      if (step.kind == Step::Check) {
        result.target = &original;
        return true;
      }
      visitor.visit(step);
    }
    return false;
  };

  // Freeze observations before substitutions introduce extra array reads.
  std::map<size_t, std::vector<encode::Term>> reads;
  if (witness)
    for (const auto &summary : trace.summaryRanges())
      for (size_t i = summary.begin; i < summary.end; ++i)
        if (trace[i].kind == Step::Call)
          reads[i] = model.replayReads(trace[i].value, summary.index);

  // Summary ends advance monotonically. Index the suffix only when a
  // partial replay needs it. A violated check bounds each search window.
  std::map<uint32_t, size_t> lastCall;
  size_t windowEnd = 0;
  auto reused = [&](size_t begin, uint32_t loc) {
    if (begin > windowEnd || !windowEnd) {
      lastCall.clear();
      for (windowEnd = begin; windowEnd < trace.size(); ++windowEnd) {
        const auto &step = trace[order.index(windowEnd)];
        if (step.kind == Step::Check && step.check == violated &&
            model.reaches(step.guard))
          break;
        if (step.kind == Step::Call && model.reaches(step.guard))
          lastCall[step.loc] = windowEnd;
      }
    }
    auto it = lastCall.find(loc);
    return it != lastCall.end() && it->second >= begin;
  };

  size_t range = 0;
  for (size_t pos = 0; pos < trace.size();) {
    const auto *fragment = order.range(pos, range);
    if (!fragment) {
      const auto &step = trace[order.index(pos++)];
      if (wanted(step) && visit(step, step))
        return result;
      continue;
    }
    const auto &summary = *fragment;
    pos += summary.end - summary.begin;
    const APInt *entered = model.value(summary.guard);
    if (entered && entered->isZero())
      continue;
    if (!witness) {
      if (visitor.beginSummary && !result.barrier && entered)
        visitor.beginSummary(trace[summary.begin]);
      for (size_t i = summary.begin; i < summary.end; ++i)
        if (wanted(trace[i]) && visit(trace[i], trace[i]))
          return result;
      continue;
    }
    if (const APInt *count = entered ? model.value(summary.trips) : nullptr) {
      APInt trips = *count;
      const APInt *lower = summary.lower ? model.value(summary.lower) : nullptr;
      APInt first = lower ? *lower : APInt(trips.getBitWidth(), 0);
      // A return waypoint binds the next call at its site. Replay the prefix
      // through the last observed choice, including intervening calls. Reads
      // outside this range cannot affect its summarized memory. Unobserved
      // suffixes stay existential and cost no per-iteration work.
      APInt end = first;
      for (size_t i = summary.begin; i < summary.end && end != trips; ++i) {
        if (trace[i].kind == Step::Call) {
          for (auto read : reads[i]) {
            const APInt *v = model.value(read);
            if (!v) { end = trips; break; }
            APInt at = v->zextOrTrunc(trips.getBitWidth());
            if (at.uge(first) && at.ult(trips) && at.uge(end))
              end = at + 1;
          }
          // Reusing a call site after the loop needs all preceding calls at
          // that site, even when their return values are otherwise unused.
          if (end != trips && reused(pos, trace[i].loc))
            end = trips;
        }
        if (trace[i].kind == Step::Check && trace[i].check == violated &&
            model.reaches(trace[i].guard)) {
          const APInt *at = model.value(summary.index);
          if (!at) end = trips;
          else if (at->uge(first) && at->ult(trips) && at->uge(end)) end = *at + 1;
        }
      }
      for (APInt iteration = first; iteration.ult(end); ++iteration) {
        for (size_t i = summary.begin; i < summary.end; ++i) {
          if (!wanted(trace[i]))
            continue;
          Step step = trace[i];
          step.guard = model.atIteration(step.guard, summary.index, iteration);
          if (step.value)
            step.value = model.atIteration(step.value, summary.index, iteration);
          if (visit(trace[i], step))
            return result;
        }
      }
      if (end.ult(trips))
        for (size_t i = summary.begin; i < summary.end; ++i)
          if (trace[i].kind == Step::Branch)
            visitor.skippedBranch(trace[i]);
    } else {
      for (size_t i = summary.begin; i < summary.end; ++i) {
        const auto &step = trace[i];
        if (step.kind == Step::Call || step.kind == Step::Branch)
          visitor.omit(step, "cannot recover summary iteration count");
        else if (wanted(step) && visit(step, step))
          return result;
      }
    }
  }
  return result;
}

} // namespace vereda::witness
