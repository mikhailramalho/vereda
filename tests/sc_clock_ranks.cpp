// SC clock compression preserves all six orders of two two-event threads,
// disabled-event chains across rank-width boundaries, and atomic prefixes.
#undef NDEBUG
#include "concurrency/events.h"
#include <camada/solvers/bitwuzlasolver.h>
#include <algorithm>
#include <array>
#include <cassert>
#include <string>

using namespace vereda;
using concurrency::Event;
using concurrency::Events;

int main() {
  // A read with one possible writer gets initialization exactly when
  // that writer is disabled or later. Without initialization it must
  // observe the write. A different-width store cannot supply the byte.
  for (bool initialized : {false, true})
    for (bool extra : {false, true}) {
      camada::BitwuzlaSolver s;
      encode::Terms t(s);
      Events ledger;
      auto yes = t.boolean(true), enabled = t.symbol("enabled", s.mkBoolSort());
      auto addr = t.bv(1, 64), put = t.symbol("put", s.mkBVSort(64));
      auto get = t.symbol("get", s.mkBVSort(64)), read = t.symbol("read", s.mkBVSort(8));
      auto zero = t.bv(0, 8), one = t.bv(1, 8);
      ledger.events = {
          {Event::Write, 0, 0, enabled, put, addr, one, 8},
          {Event::Read, 1, 1, yes, get, addr, read, 8}};
      if (extra)
        ledger.events.push_back({Event::Write, 1, 2, yes, t.symbol("later", s.mkBVSort(64)),
                                 addr, t.bv(2, 16), 16});
      if (initialized)
        ledger.initial.push_back({addr, zero, 8});
      concurrency::sequentiallyConsistent(t, ledger);
      auto written = t.land(enabled, t.ult(put, get));
      auto ok = t.ite(written, t.eq(read, one), initialized ? t.eq(read, zero) : t.boolean(false));
      assert(s.checkSatAssuming({t.queryTerm(written)}) == camada::CheckResult::SAT);
      assert(s.checkSatAssuming({t.queryTerm(t.lnot(written))}) ==
             (initialized ? camada::CheckResult::SAT : camada::CheckResult::UNSAT));
      assert(s.checkSatAssuming({t.queryTerm(t.lnot(ok))}) == camada::CheckResult::UNSAT);
    }
  // A symbolic store in another region leaves the concrete pair intact.
  // Unknown storage must still be able to overwrite its second byte.
  for (bool unknown : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    int concrete, symbolic;
    auto clock = [&](unsigned i) {
      return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
    };
    auto yes = t.boolean(true), zero = t.bv(0, 8);
    auto p = t.bv(1, 64), q = t.bv(2, 64), index = t.symbol("index", s.mkBVSort(64));
    auto x = t.symbol("x", s.mkBVSort(8)), y = t.symbol("y", s.mkBVSort(8));
    auto put = clock(0), change = clock(1), get = clock(2);
    ledger.events = {
        {Event::Write, 0, 0, yes, put, p, t.bv(11, 8), 8, 0, true},
        {Event::Write, 0, 1, yes, put, q, t.bv(12, 8), 8, 0, true},
        {Event::Write, 0, 2, yes, change, index, t.bv(99, 8), 8, 0, true},
        {Event::Read, 0, 3, yes, get, p, x, 8, 0, true, zero},
        {Event::Read, 0, 4, yes, get, q, y, 8, 0, true, zero}};
    for (auto &e : ledger.events)
      e.region = &concrete;
    ledger.events[2].region = unknown ? nullptr : &symbolic;
    concurrency::sequentiallyConsistent(t, ledger);
    t.addConstraint(t.eq(index, unknown ? q : t.bv(3, 64)));
    auto expected = t.land(t.eq(x, t.bv(11, 8)), t.eq(y, t.bv(unknown ? 99 : 12, 8)));
    assert(s.checkSatAssuming({t.queryTerm(expected)}) == camada::CheckResult::SAT);
    assert(s.checkSatAssuming({t.queryTerm(t.lnot(expected))}) == camada::CheckResult::UNSAT);
  }
  // A symbolic store competes with a whole block in a large byte ledger.
  // The RMW observes the old byte and supplies its replacement only when
  // enabled and later than the block. Compare provenance as well as data.
  // Concrete reads make direct comparisons cheap. With a symbolic
  // permutation of the same reads the two writer histories are shared.
  for (bool symbolic : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto clock = [&](unsigned i) {
      return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
    };
    auto put = clock(0), update = clock(1), get = clock(2);
    auto enabled = t.symbol("enabled", s.mkBoolSort());
    auto yes = t.boolean(true), zero = t.bv(0, 40);
    auto addr = t.ite(t.symbol("select", s.mkBoolSort()), t.bv(5, 64), t.bv(6, 64));
    auto old = t.symbol("old", s.mkBVSort(40)), replacement = t.bv(0x201, 40);
    for (unsigned i = 0; i < 256; ++i)
      ledger.events.push_back({Event::Write, 0, i, yes, put, t.bv(i, 64), t.bv(256 + i, 40),
                               40, 0, true});
    ledger.events.push_back({Event::RMW, 1, 256, enabled, update, addr, replacement, 40, 0,
                             true, zero, old});
    auto swap = symbolic ? t.symbol("swap", s.mkBoolSort()) : t.boolean(false);
    auto correct = t.boolean(true);
    for (unsigned i = 0; i < 256; ++i) {
      auto value = t.symbol("read" + std::to_string(i), s.mkBVSort(40));
      auto at = t.ite(swap, t.bv(i ^ 1, 64), t.bv(i, 64));
      ledger.events.push_back({Event::Read, 2, 257 + i, yes, get, at, value, 40, 0, true, zero});
      auto original = t.ite(swap, t.bv(256 + (i ^ 1), 40), t.bv(256 + i, 40));
      auto expected = t.ite(t.ult(put, get), original, zero);
      auto last = t.land(enabled, t.land(t.ult(update, get),
          t.lor(t.ult(get, put), t.ult(put, update))));
      expected = t.ite(t.land(last, t.eq(at, addr)), replacement, expected);
      correct = t.land(correct, t.eq(value, expected));
    }
    auto prior = t.ite(t.ult(put, update), t.add(t.bv(256, 40), t.extract(addr, 39, 0)), zero);
    correct = t.land(correct, t.lor(t.lnot(enabled), t.eq(old, prior)));
    concurrency::sequentiallyConsistent(t, ledger);
    auto check = [&](encode::Term condition) {
      return encode::checked(s, s.checkSatAssuming({t.queryTerm(condition)}));
    };
    assert(check(t.land(enabled, t.land(t.ult(put, update), t.ult(update, get)))) ==
           camada::CheckResult::SAT);
    assert(check(t.land(t.lnot(enabled), t.ult(get, put))) == camada::CheckResult::SAT);
    assert(check(t.lnot(correct)) == camada::CheckResult::UNSAT);
  }
  // A completed join orders the first worker before a later spawn. A
  // skipped join must leave the second worker free to read initialization.
  // An intervening store can overwrite the first only when it runs and
  // aliases the read.
  for (bool joined : {false, true})
    for (bool enabled : {false, true})
      for (bool aliases : {false, true}) {
        camada::BitwuzlaSolver s;
        encode::Terms t(s);
        Events ledger;
        auto x = t.bv(1, 64), addr = t.symbol("addr", s.mkBVSort(64));
        auto early = t.symbol("early", s.mkBVSort(8));
        auto late = t.symbol("late", s.mkBVSort(8));
        auto yes = t.boolean(true), zero = t.bv(0, 8);
        auto clock = [&](unsigned i) {
          return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
        };
        ledger.events = {
            {Event::Read, 0, 0, yes, clock(0), x, early, 8, 0, true, zero},
            {Event::Create, 0, 1, yes, clock(1)},
            {Event::Join, 0, 2, yes, clock(2)},
            {Event::Create, 0, 3, yes, clock(3)},
            {Event::Write, 1, 4, yes, clock(4), x, t.bv(1, 8), 8, 0, true},
            {Event::Write, 1, 5, t.boolean(enabled), clock(5), addr, t.bv(2, 8), 8, 0, true},
            {Event::End, 1, 6, yes, clock(6)},
            {Event::Read, 2, 7, yes, clock(7), x, late, 8, 0, true, zero}};
        ledger.edges = {{1, 4}, {6, 2, t.boolean(joined)}, {3, 7}};
        concurrency::sequentiallyConsistent(t, ledger);
        t.addConstraint(t.eq(addr, t.bv(aliases ? 1 : 2, 64)));
        auto expected = t.eq(late, t.bv(enabled && aliases ? 2 : 1, 8));
        auto check = [&](encode::Term condition) {
          return encode::checked(s, s.checkSatAssuming({t.queryTerm(condition)}));
        };
        assert(check(t.lnot(t.eq(early, zero))) == camada::CheckResult::UNSAT);
        assert(check(expected) == camada::CheckResult::SAT);
        assert(check(t.eq(late, zero)) ==
               (joined ? camada::CheckResult::UNSAT : camada::CheckResult::SAT));
        if (joined) assert(check(t.lnot(expected)) == camada::CheckResult::UNSAT);
      }
  // Worker 2 joins worker 1 only on the branch that writes two. Worker 3
  // starts after worker 2 finishes. When main joins worker 1 instead, its
  // store can still come last. A disabled middle store cannot chain order.
  {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto yes = t.boolean(true), joined = t.symbol("joined", s.mkBoolSort());
    auto other = t.lnot(joined);
    auto x = t.bv(1, 64), ptr = t.symbol("ptr", s.mkBVSort(64));
    auto read = t.symbol("read", s.mkBVSort(8));
    auto clock = [&](unsigned i) {
      return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
    };
    ledger.events = {
        {Event::Create, 0, 0, yes, clock(0)},
        {Event::Create, 0, 1, yes, clock(1)},
        {Event::Join, 0, 2, yes, clock(2)},
        {Event::Create, 0, 3, yes, clock(3)},
        {Event::Join, 0, 4, yes, clock(4)},
        {Event::Join, 0, 5, other, clock(5)},
        {Event::Read, 0, 6, other, clock(6), x, read, 8, 0, true, t.bv(0, 8)},
        {Event::Write, 1, 7, yes, clock(7), ptr, t.bv(1, 8), 8, 0, true},
        {Event::End, 1, 8, yes, clock(8)},
        {Event::Join, 2, 9, yes, clock(9)},
        {Event::Write, 2, 10, joined, clock(10), ptr, t.bv(2, 8), 8, 0, true},
        {Event::End, 2, 11, yes, clock(11)},
        {Event::Write, 3, 12, yes, clock(12), ptr, t.bv(3, 8), 8, 0, true},
        {Event::End, 3, 13, yes, clock(13)}};
    ledger.edges = {{0, 7}, {1, 9}, {11, 2}, {3, 12}, {13, 4}, {8, 5, other}, {8, 9, joined}};
    concurrency::sequentiallyConsistent(t, ledger);
    t.addConstraint(other);
    t.addConstraint(t.eq(ptr, x));
    for (unsigned value : {0, 1, 2, 3}) {
      auto result = s.checkSatAssuming({t.queryTerm(t.eq(read, t.bv(value, 8)))});
      assert(encode::checked(s, result) ==
             (value == 1 || value == 3 ? camada::CheckResult::SAT : camada::CheckResult::UNSAT));
    }
  }
  // A successful join orders the first worker before the guarded read.
  // The following unguarded read must not inherit that prefix. The next
  // spawn is too late to supply either read, even for identical stores.
  for (bool common : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto clock = [&](unsigned i) {
      return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
    };
    auto joined = t.symbol("joined", s.mkBoolSort());
    auto enabled = t.symbol("enabled", s.mkBoolSort());
    auto first = t.symbol("first", s.mkBVSort(8));
    auto next = t.symbol("next", s.mkBVSort(8));
    auto x = t.bv(5, 64), yes = t.boolean(true), zero = t.bv(0, 8), one = t.bv(1, 8);
    ledger.events = {
        {Event::Create, 0, 0, yes, clock(0)},
        {Event::Join, 0, 1, yes, clock(1)},
        {Event::Read, 0, 2, joined, clock(2), x, first, 8, 0, true, zero},
        {Event::Read, 0, 3, yes, clock(3), x, next, 8, 0, true, zero},
        {Event::Create, 0, 4, yes, clock(4)},
        {Event::Local, 1, 5, yes, clock(5)},
        {Event::Write, 1, 6, enabled, clock(6), x, one, 8, 0, true},
        {Event::End, 1, 7, yes, clock(7)},
        {Event::Write, 2, 8, yes, clock(8), x, common ? one : t.bv(2, 8), 8, 0, true}};
    ledger.edges = {{4, 8}, {7, 1, joined}, {0, 5}};
    concurrency::sequentiallyConsistent(t, ledger);
    auto check = [&](encode::Term condition) {
      return encode::checked(s, s.checkSatAssuming({t.queryTerm(condition)}));
    };
    auto expected = t.ite(enabled, one, zero);
    auto both = t.land(t.eq(first, expected), t.eq(next, expected));
    assert(check(t.land(joined, t.lnot(both))) == camada::CheckResult::UNSAT);
    assert(check(t.land(joined, enabled)) == camada::CheckResult::SAT);
    assert(check(t.land(t.lnot(enabled), t.lnot(t.eq(next, zero)))) ==
           camada::CheckResult::UNSAT);
    for (auto value : {zero, one})
      assert(check(t.land(t.lnot(joined), t.land(enabled, t.eq(next, value)))) ==
             camada::CheckResult::SAT);
  }
  // Equal writes permit an existence check, but a disabled store and
  // the read side of an RMW cannot initialize the cell.
  for (bool initialized : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto x = t.bv(1, 64), value = t.bv(7, 32);
    auto read = t.symbol("read", s.mkBVSort(32));
    auto enabled = t.symbol("enabled", s.mkBoolSort());
    if (initialized)
      ledger.initial = {{x, t.bv(0, 32), 32}};
    auto a = t.symbol("a", s.mkBVSort(64)), b = t.symbol("b", s.mkBVSort(64));
    auto c = t.symbol("c", s.mkBVSort(64));
    ledger.events = {{Event::Write, 0, 0, enabled, a, x, value, 32},
                     {Event::Write, 0, 1, t.boolean(true), c, x, value, 32},
                     {Event::RMW, 1, 1, t.boolean(true), b, x, value, 32}};
    ledger.events.back().readValue = read;
    concurrency::sequentiallyConsistent(t, ledger);
    auto written = t.lor(t.land(enabled, t.ult(a, b)), t.ult(c, b));
    auto expected = t.ite(written, t.eq(read, value),
                          initialized ? t.eq(read, t.bv(0, 32)) : t.boolean(false));
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(expected))})) ==
           camada::CheckResult::UNSAT);
    for (auto guard : {written, t.land(t.lnot(enabled), t.ult(b, c)), t.ult(b, a)})
      assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(guard)})) ==
             (initialized || guard == written ? camada::CheckResult::SAT
                                               : camada::CheckResult::UNSAT));
  }
  // A foreign instruction can occur on either side of one scheduling
  // step, even when the release is disabled, but never in its interior.
  for (bool complete : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    std::array<encode::Term, 4> clocks;
    for (unsigned i = 0; i < clocks.size(); ++i) {
      clocks[i] = t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
      ledger.events.push_back({Event::Local, unsigned(i == 3), i,
                               t.boolean(i != 2 || complete), clocks[i]});
    }
    ledger.sections.push_back({0, 2});
    concurrency::sequentiallyConsistent(t, ledger);
    auto before = t.ult(clocks[3], clocks[0]);
    auto after = t.ult(clocks[2], clocks[3]);
    for (auto side : {before, after})
      assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(side)})) ==
             camada::CheckResult::SAT);
    auto ordered = t.land(t.ult(clocks[0], clocks[1]), t.ult(clocks[1], clocks[2]));
    auto valid = t.land(ordered, t.lor(before, after));
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(valid))})) ==
           camada::CheckResult::UNSAT);
  }
  // Sections of two threads may take equal step ranks. Their disjoint slot
  // ranges then put the lower thread's whole section first. Either way no
  // instruction of one lies inside the other.
  {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    std::array<encode::Term, 6> clocks;
    for (unsigned i = 0; i < clocks.size(); ++i) {
      clocks[i] = t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
      ledger.events.push_back({Event::Local, unsigned(i >= 3), i, t.boolean(true), clocks[i]});
    }
    ledger.sections = {{0, 2}, {3, 5}};
    concurrency::sequentiallyConsistent(t, ledger);
    // Six slots take three bits below the step rank.
    auto tied = t.eq(t.extract(clocks[0], 63, 3), t.extract(clocks[3], 63, 3));
    auto first = t.ult(clocks[2], clocks[3]), second = t.ult(clocks[5], clocks[0]);
    for (auto order : {t.land(tied, first), t.lnot(tied), second})
      assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(order)})) ==
             camada::CheckResult::SAT);
    auto valid = t.land(t.lor(first, second), t.lor(t.lnot(tied), first));
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(valid))})) ==
           camada::CheckResult::UNSAT);
  }
  // Initialization and overwritten/future writes are impossible sources even
  // when an intervening write is conditional. Check both control-flow arms.
  for (bool overwrite : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto x = t.bv(1, 64), read = t.symbol("read", s.mkBVSort(32));
    ledger.initial = {{x, t.bv(0, 32), 32}};
    for (unsigned i = 0; i < 4; ++i)
      ledger.events.push_back({i == 2 ? Event::Read : Event::Write, 0, i,
          t.boolean(i != 1 || overwrite),
          t.symbol("clock_" + std::to_string(i), s.mkBVSort(64)),
          x, i == 2 ? read : t.bv(i == 3 ? 99 : i + 1, 32), 32});
    concurrency::sequentiallyConsistent(t, ledger);
    auto expected = t.eq(read, t.bv(overwrite ? 2 : 1, 32));
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(expected)})) ==
           camada::CheckResult::SAT);
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(expected))})) ==
           camada::CheckResult::UNSAT);
  }
  // A thread-exclusive RMW reads the previous enabled value before
  // updating it. A foreign access to a different cell may tie its rank.
  for (bool enabled : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto x = t.bv(1, 64), y = t.bv(2, 64);
    auto before = t.symbol("before", s.mkBVSort(32));
    auto after = t.symbol("after", s.mkBVSort(32));
    auto a = t.symbol("a", s.mkBVSort(64)), b = t.symbol("b", s.mkBVSort(64));
    auto c = t.symbol("c", s.mkBVSort(64));
    ledger.initial = {{x, t.bv(7, 32), 32}};
    ledger.events = {
        {Event::RMW, 0, 0, t.boolean(enabled), a, x, t.bv(8, 32), 32},
        {Event::Read, 0, 1, t.boolean(true), b, x, after, 32},
        {Event::Write, 1, 2, t.boolean(true), c, y, t.bv(9, 32), 32}};
    ledger.events.front().readValue = before;
    t.addConstraint(t.eq(t.extract(a, 63, 1), t.extract(c, 63, 1)));
    concurrency::sequentiallyConsistent(t, ledger);
    auto expected = t.land(t.ult(a, c), t.eq(after, t.bv(enabled ? 8 : 7, 32)));
    if (enabled) expected = t.land(expected, t.eq(before, t.bv(7, 32)));
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(expected)})) ==
           camada::CheckResult::SAT);
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(expected))})) ==
           camada::CheckResult::UNSAT);
  }
  // A write at the same rank blocks initialization exactly when its
  // thread id is lower. Force both directions of the tie.
  for (unsigned writer : {0u, 1u}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto x = t.bv(1, 64), read = t.symbol("read", s.mkBVSort(32));
    ledger.initial = {{x, t.bv(0, 32), 32}};
    ledger.events = {
        {Event::Write, writer, 0, t.boolean(true), t.bv(2 + writer, 64), x, t.bv(7, 32), 32},
        {Event::Read, 1 - writer, 1, t.boolean(true), t.bv(3 - writer, 64), x, read, 32}};
    concurrency::sequentiallyConsistent(t, ledger);
    auto expected = t.eq(read, t.bv(writer == 0 ? 7 : 0, 32));
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(expected)})) ==
           camada::CheckResult::SAT);
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(expected))})) ==
           camada::CheckResult::UNSAT);
  }
  // Three threads need two tag bits. Force the source to the top rank
  // and let the reader follow at the same rank, ordered by its tag.
  {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto x = t.bv(1, 64), read = t.symbol("read", s.mkBVSort(32));
    for (unsigned i = 0; i < 3; ++i)
      ledger.events.push_back({i == 0 ? Event::Local : i == 1 ? Event::Write : Event::Read,
          i, i, t.boolean(true), t.symbol("clock_" + std::to_string(i), s.mkBVSort(64)),
          x, i == 2 ? read : t.bv(7, 32), 32});
    t.addConstraint(t.eq(ledger.events[1].clock, t.bv(13, 64)));
    concurrency::sequentiallyConsistent(t, ledger);
    auto expected = t.land(t.eq(ledger.events[2].clock, t.bv(14, 64)),
                           t.eq(read, t.bv(7, 32)));
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(expected)})) ==
           camada::CheckResult::SAT);
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(expected))})) ==
           camada::CheckResult::UNSAT);
  }
  // A foreign write can intervene without protection, and after a region has
  // ended. Neither case may forward the earlier local value to the read.
  for (bool protectedWrite : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto x = t.bv(1, 64), read = t.symbol("read", s.mkBVSort(32));
    ledger.initial = {{x, t.bv(0, 32), 32}};
    for (unsigned i = 0; i < 5; ++i) {
      auto kind = i == 0 ? (protectedWrite ? Event::AtomicBegin : Event::Local) :
                  i == 2 ? (protectedWrite ? Event::AtomicEnd : Event::Local) :
                  i == 3 ? Event::Read : Event::Write;
      ledger.events.push_back({kind, i == 4 ? 1u : 0u, i, t.boolean(true),
          t.symbol("clock_" + std::to_string(i), s.mkBVSort(64)),
          x, i == 3 ? read : t.bv(i == 4 ? 2 : 1, 32), 32});
    }
    std::array<unsigned, 5> order{0, 1, 2, 4, 3};
    for (unsigned i = 1; i < 5; ++i)
      t.addConstraint(t.ult(ledger.events[order[i - 1]].clock,
                            ledger.events[order[i]].clock));
    concurrency::sequentiallyConsistent(t, ledger);
    auto expected = t.eq(read, t.bv(2, 32));
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(expected)})) ==
           camada::CheckResult::SAT);
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(expected))})) ==
           camada::CheckResult::UNSAT);
  }
  // A foreign write may precede or follow a closed region, and may only
  // precede an open one. A conditional local write forwards only when enabled.
  for (bool closed : {false, true}) for (bool written : {false, true}) {
    for (unsigned foreignPosition = 0; foreignPosition < 5; ++foreignPosition) {
      camada::BitwuzlaSolver s;
      encode::Terms t(s);
      Events ledger;
      auto x = t.bv(1, 64), read = t.symbol("read", s.mkBVSort(32));
      ledger.initial = {{x, t.bv(0, 32), 32}};
      for (unsigned i = 0; i < 5; ++i) {
        auto kind = i == 0 ? Event::AtomicBegin : i == 2 ? Event::Read :
                    i == 3 ? Event::AtomicEnd : Event::Write;
        ledger.events.push_back({kind, i == 4 ? 1u : 0u, i,
            t.boolean(i == 1 ? written : i == 3 ? closed : true),
            t.symbol("clock_" + std::to_string(i), s.mkBVSort(64)),
            x, i == 2 ? read : t.bv(i == 4 ? 9 : 1, 32), 32});
      }
      std::vector<unsigned> order{0, 1, 2, 3};
      order.insert(order.begin() + foreignPosition, 4);
      for (unsigned i = 1; i < 5; ++i)
        t.addConstraint(t.ult(ledger.events[order[i - 1]].clock,
                              ledger.events[order[i]].clock));
      concurrency::sequentiallyConsistent(t, ledger);
      if (foreignPosition != 0 && !(closed && foreignPosition == 4)) {
        assert(encode::checked(s, s.checkSatAssuming({})) == camada::CheckResult::UNSAT);
        continue;
      }
      auto expected = t.eq(read, t.bv(written ? 1 : foreignPosition == 0 ? 9 : 0, 32));
      assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(expected)})) ==
             camada::CheckResult::SAT);
      assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(expected))})) ==
             camada::CheckResult::UNSAT);
    }
  }
  for (unsigned count : {0, 1, 2, 3, 4, 7, 8, 9, 15, 16, 17, 31, 32, 33}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    for (unsigned i = 0; i < count; ++i)
      ledger.events.push_back({Event::Local, 0, i, t.boolean(i == 0 || i + 1 == count),
          t.symbol("clock_" + std::to_string(i), s.mkBVSort(64))});
    concurrency::sequentiallyConsistent(t, ledger);
    assert(encode::checked(s, s.checkSatAssuming({})) == camada::CheckResult::SAT);
  }

  std::array<unsigned, 4> order{0, 1, 2, 3};
  unsigned schedules = 0;
  do {
    auto position = [&](unsigned event) {
      return std::find(order.begin(), order.end(), event) - order.begin();
    };
    if (position(0) > position(1) || position(2) > position(3)) continue;
    ++schedules;
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto x = t.bv(1, 64), y = t.bv(2, 64);
    auto a = t.symbol("a", s.mkBVSort(32)), b = t.symbol("b", s.mkBVSort(32));
    ledger.initial = {{x, t.bv(0, 32), 32}, {y, t.bv(0, 32), 32}};
    for (unsigned i = 0; i < 4; ++i) {
      auto object = i == 0 || i == 3 ? x : y;
      auto value = i == 1 ? a : i == 3 ? b : t.bv(1, 32);
      ledger.events.push_back({i % 2 ? Event::Read : Event::Write, i / 2, i,
          t.boolean(true), t.symbol("clock_" + std::to_string(i), s.mkBVSort(64)),
          object, value, 32});
    }
    // Fix relative order only, leaving ranks free. The independent SC
    // interpreter below computes the two observations for this schedule.
    for (unsigned i = 1; i < 4; ++i)
      t.addConstraint(t.ult(ledger.events[order[i - 1]].clock,
                            ledger.events[order[i]].clock));
    concurrency::sequentiallyConsistent(t, ledger);
    unsigned xv = 0, yv = 0, av = 0, bv = 0;
    for (unsigned event : order) {
      if (event == 0) xv = 1;
      if (event == 1) av = yv;
      if (event == 2) yv = 1;
      if (event == 3) bv = xv;
    }
    auto expected = t.land(t.eq(a, t.bv(av, 32)), t.eq(b, t.bv(bv, 32)));
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(expected)})) ==
           camada::CheckResult::SAT);
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(expected))})) ==
           camada::CheckResult::UNSAT);
  } while (std::next_permutation(order.begin(), order.end()));
  assert(schedules == 6);

  // A skipped join permits the store to precede the worker. Once the
  // worker starts, either enabled byte excludes a store inside the region,
  // even if an earlier byte at the same clock has a different guard.
  for (bool joined : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto clock = [&](unsigned i) {
      return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
    };
    auto start = clock(0), finish = clock(1), put = clock(3);
    auto yes = t.boolean(true), byte = t.bv(1, 8);
    auto a = t.symbol("a", s.mkBoolSort()), b = t.symbol("b", s.mkBoolSort());
    auto addr = t.symbol("addr", s.mkBVSort(64));
    ledger.events = {
        {Event::AtomicBegin, 0, 0, yes, start},
        {Event::AtomicEnd, 0, 1, yes, finish},
        {Event::Join, 1, 2, yes, clock(2)},
        {Event::Write, 1, 3, a, put, addr, byte, 8, 0, true},
        {Event::Write, 1, 4, b, put, t.bv(2, 64), byte, 8, 0, true},
        {Event::Write, 1, 5, b, put, t.bv(3, 64), byte, 8, 0, true}};
    ledger.edges = {{1, 2, t.boolean(joined)}};
    concurrency::sequentiallyConsistent(t, ledger);
    auto check = [&](encode::Term condition) {
      return encode::checked(s, s.checkSatAssuming({t.queryTerm(condition)}));
    };
    auto inside = t.land(t.ult(start, put), t.ult(put, finish));
    assert(check(t.land(inside, t.lor(a, b))) == camada::CheckResult::UNSAT);
    assert(check(inside) == (joined ? camada::CheckResult::UNSAT
                                   : camada::CheckResult::SAT));
    assert(check(t.land(t.ult(finish, put), t.land(a, b))) == camada::CheckResult::SAT);
  }

  // In a certified balanced section, the first local store dominates
  // the read. A later enabled alias can still replace it. The high bit
  // models a tag (or initialization) and must travel with the data.
  for (bool symbolic : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto yes = t.boolean(true), x = t.bv(1, 64);
    auto addr = t.symbol("addr", s.mkBVSort(64));
    auto replace = t.symbol("replace", s.mkBoolSort());
    auto close = t.symbol("close", s.mkBoolSort());
    auto before = t.symbol("before", s.mkBoolSort());
    auto after = t.symbol("after", s.mkBoolSort());
    auto read = t.symbol("read", s.mkBVSort(41));
    auto tagged = t.bv((1ULL << 40) | 7, 41), other = t.bv(7, 41);
    auto clock = [&](unsigned i) {
      return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
    };
    auto start = clock(0), end = clock(4), first = clock(5), last = clock(6);
    ledger.events = {
        {Event::AtomicBegin, 1, 0, yes, start},
        {Event::Write, 1, 1, yes, clock(1), x, tagged, 41, 0, true},
        {Event::Write, 1, 2, replace, clock(2), symbolic ? addr : t.bv(2, 64), other, 41, 0, true},
        {Event::Read, 1, 3, yes, clock(3), x, read, 41, 0, true, t.bv(0, 41)},
        {Event::AtomicEnd, 1, 4, close, end},
        {Event::Write, 0, 5, before, first, x, t.bv(9, 41), 41, 0, true},
        {Event::Local, 0, 6, t.boolean(false), last},
        {Event::Local, 0, 7, after, last}};
    ledger.sections.push_back({0, 4});
    concurrency::sequentiallyConsistent(t, ledger);
    auto check = [&](encode::Term condition) {
      return encode::checked(s, s.checkSatAssuming({t.queryTerm(condition)}));
    };
    auto replaced = symbolic ? t.land(replace, t.eq(addr, x)) : t.boolean(false);
    assert(check(t.lnot(t.eq(read, t.ite(replaced, other, tagged)))) == camada::CheckResult::UNSAT);
    auto later = t.land(t.lnot(close), t.ult(start, last));
    assert(check(t.land(later, after)) == camada::CheckResult::UNSAT);
    assert(check(t.land(later, t.land(before, t.lnot(after)))) == camada::CheckResult::SAT);
    assert(check(t.land(t.land(t.lnot(close), before), t.ult(start, first))) ==
           camada::CheckResult::UNSAT);
    assert(check(t.land(close, t.land(after, t.ult(end, last)))) == camada::CheckResult::SAT);
  }

  // A single call can read disjoint buffers under different guards at
  // the same clock. A disabled first argument must not hide the second.
  {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto clock = t.symbol("clock", s.mkBVSort(64));
    auto a = t.symbol("a", s.mkBVSort(8)), b = t.symbol("b", s.mkBVSort(8));
    ledger.events = {
        {Event::Read, 0, 0, t.boolean(false), clock, t.bv(1, 64), a, 8, 0, true, t.bv(1, 8)},
        {Event::Read, 0, 1, t.boolean(true), clock, t.bv(8, 64), b, 8, 0, true, t.bv(2, 8)}};
    ledger.events[1].startsAccess = true;
    concurrency::sequentiallyConsistent(t, ledger);
    assert(s.checkSatAssuming({t.queryTerm(t.lnot(t.eq(b, t.bv(2, 8))))}) ==
           camada::CheckResult::UNSAT);
    assert(s.checkSatAssuming({t.queryTerm(t.eq(a, t.bv(3, 8)))}) == camada::CheckResult::SAT);
  }

  // Slot adjacency alone cannot pair markers. Here a different path
  // bypasses the middle end and begin, and the final end closes the first.
  {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto yes = t.boolean(true), no = t.boolean(false);
    auto clock = [&](unsigned i) {
      return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
    };
    auto end = clock(3), foreign = clock(4);
    ledger.events = {
        {Event::AtomicBegin, 0, 0, yes, clock(0)},
        {Event::AtomicEnd, 0, 1, no, clock(1)},
        {Event::AtomicBegin, 0, 2, no, clock(2)},
        {Event::AtomicEnd, 0, 3, yes, end},
        {Event::Local, 1, 4, yes, foreign}};
    ledger.sections = {{0, 1}, {2, 3}};
    concurrency::sequentiallyConsistent(t, ledger);
    assert(s.checkSatAssuming({t.queryTerm(t.ult(end, foreign))}) == camada::CheckResult::SAT);
  }

  // Two alternative outer ends model branch-specific exits. Either one may
  // close the region, or neither may execute in a stopped prefix. Enumerate
  // all relative orders, including placement of the disabled instructions.
  for (unsigned mode = 0; mode < 3; ++mode) {
    std::array<unsigned, 6> order{0, 1, 2, 3, 4, 5};
    do {
      auto pos = [&](unsigned event) {
        return std::find(order.begin(), order.end(), event) - order.begin();
      };
      if (!(pos(0) < pos(1) && pos(1) < pos(2) && pos(2) < pos(3) && pos(4) < pos(5)))
        continue;
      camada::BitwuzlaSolver s;
      encode::Terms t(s);
      Events ledger;
      auto x = t.bv(1, 64), read = t.symbol("read", s.mkBVSort(32));
      ledger.initial = {{x, t.bv(0, 32), 32}};
      for (unsigned i = 0; i < 6; ++i) {
        auto kind = i == 0 ? Event::AtomicBegin : i == 1 ? Event::Write :
                    i < 4 ? Event::AtomicEnd : i == 4 ? Event::Read : Event::Local;
        bool enabled = i == 2 ? mode == 0 : i == 3 ? mode == 1 : true;
        ledger.events.push_back({kind, i < 4 ? 0u : 1u, i, t.boolean(enabled),
            t.symbol("clock_" + std::to_string(i), s.mkBVSort(64)),
            x, i == 4 ? read : t.bv(1, 32), 32});
      }
      for (unsigned i = 1; i < 6; ++i)
        t.addConstraint(t.ult(ledger.events[order[i - 1]].clock,
                              ledger.events[order[i]].clock));
      concurrency::sequentiallyConsistent(t, ledger);
      bool valid = true;
      for (unsigned foreign : {4, 5})
        if (pos(foreign) > pos(0) && (mode == 2 || pos(foreign) < pos(mode + 2)))
          valid = false;
      if (!valid) {
        assert(encode::checked(s, s.checkSatAssuming({})) == camada::CheckResult::UNSAT);
        continue;
      }
      auto expected = t.eq(read, t.bv(pos(4) > pos(1) ? 1 : 0, 32));
      assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(expected)})) ==
             camada::CheckResult::SAT);
      assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(expected))})) ==
             camada::CheckResult::UNSAT);
    } while (std::next_permutation(order.begin(), order.end()));
  }
  // Main's stores precede the worker's create, and the worker's own store
  // follows them in program order: the read takes the last enabled aliasing
  // one without a source clock. A store by a concurrent worker needs one.
  for (bool concurrent : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto x = t.bv(1, 64), addr = t.symbol("addr", s.mkBVSort(64));
    auto enabled = t.symbol("enabled", s.mkBoolSort());
    auto own = t.symbol("own", s.mkBoolSort());
    auto read = t.symbol("read", s.mkBVSort(8));
    auto yes = t.boolean(true), zero = t.bv(0, 8);
    auto clock = [&](unsigned i) {
      return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
    };
    ledger.events = {
        {Event::Write, 0, 0, yes, clock(0), x, t.bv(1, 8), 8, 0, true},
        {Event::Write, 0, 1, enabled, clock(1), addr, t.bv(2, 8), 8, 0, true},
        {Event::Create, 0, 2, yes, clock(2)},
        {Event::Create, 0, 3, yes, clock(3)},
        {Event::Local, 1, 4, yes, clock(4)},
        {Event::Write, 1, 5, own, clock(5), x, t.bv(3, 8), 8, 0, true},
        {Event::Read, 1, 6, yes, clock(6), x, read, 8, 0, true, zero},
        {Event::Write, 2, 7, t.boolean(concurrent), clock(7), x, t.bv(4, 8), 8, 0, true}};
    ledger.edges = {{2, 4}, {3, 7}};
    concurrency::sequentiallyConsistent(t, ledger);
    std::string formula;
    s.dump(formula);
    assert((formula.find("sc_source") != std::string::npos) == concurrent);
    auto main = t.ite(t.land(enabled, t.eq(addr, x)), t.bv(2, 8), t.bv(1, 8));
    auto expected = t.eq(read, t.ite(own, t.bv(3, 8), main));
    auto check = [&](encode::Term condition) {
      return encode::checked(s, s.checkSatAssuming({t.queryTerm(condition)}));
    };
    assert(check(expected) == camada::CheckResult::SAT);
    assert(check(t.lnot(expected)) ==
           (concurrent ? camada::CheckResult::SAT : camada::CheckResult::UNSAT));
    if (concurrent) assert(check(t.eq(read, t.bv(4, 8))) == camada::CheckResult::SAT);
  }
  // An indivisible pair hides its first store from a foreign read only
  // when the replacement is mandatory. A local RMW still sees that store.
  for (bool balanced : {false, true})
    for (int mode = 0; mode <= (balanced ? 2 : 1); ++mode) {
      // A cut before the RMW also disables the only closing end in mode 2.
      bool conditional = mode == 1;
      camada::BitwuzlaSolver s;
      encode::Terms t(s);
      Events ledger;
      auto x = t.bv(1, 64), yes = t.boolean(true), zero = t.bv(0, 8);
      auto read = t.symbol("read", s.mkBVSort(8)), old = t.symbol("old", s.mkBVSort(8));
      auto enabled = mode ? t.symbol("enabled", s.mkBoolSort()) : yes;
      auto clock = [&](unsigned i) {
        return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
      };
      ledger.events = {
          {balanced ? Event::AtomicBegin : Event::Local, 0, 0, yes, clock(0)},
          {Event::Write, 0, 1, yes, clock(1), x, t.bv(1, 8), 8, 0, true},
          {Event::RMW, 0, 2, enabled, clock(2), x, t.bv(2, 8), 8, 0, true, zero, old},
          {balanced ? Event::AtomicEnd : Event::Local, 0, 3, mode == 2 ? enabled : yes, clock(3)},
          {Event::Read, 1, 4, yes, clock(4), x, read, 8, 0, true, zero}};
      if (!balanced) ledger.sections.push_back({0, 3});
      concurrency::sequentiallyConsistent(t, ledger);
      std::string formula;
      s.dump(formula);
      assert((formula.find("sc_source") != std::string::npos) == conditional);
      auto check = [&](encode::Term condition) {
        return encode::checked(s, s.checkSatAssuming({t.queryTerm(condition)}));
      };
      assert(check(t.land(enabled, t.lnot(t.eq(old, t.bv(1, 8))))) == camada::CheckResult::UNSAT);
      auto first = t.eq(read, t.bv(1, 8));
      assert(check(t.land(enabled, first)) == camada::CheckResult::UNSAT);
      assert(check(first) == (conditional ? camada::CheckResult::SAT : camada::CheckResult::UNSAT));
      assert(check(t.eq(read, zero)) == camada::CheckResult::SAT);
      assert(check(t.eq(read, t.bv(2, 8))) == camada::CheckResult::SAT);
    }
  // Seeing a published flag orders the payload stores before the
  // conditional read. A second publisher makes the initial value
  // possible again, so keep the source clock in that case.
  for (bool competing : {false, true}) {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto x = t.bv(1, 64), flag = t.bv(2, 64), yes = t.boolean(true);
    auto zero = t.bv(0, 8), one = t.bv(1, 8), two = t.bv(2, 8);
    auto seen = t.symbol("seen", s.mkBVSort(8)), read = t.symbol("read", s.mkBVSort(8));
    auto active = t.lnot(t.eq(seen, zero));
    auto clock = [&](unsigned i) {
      return t.symbol("clock_" + std::to_string(i), s.mkBVSort(64));
    };
    ledger.events = {
        {Event::Write, 0, 0, yes, clock(0), x, one, 8, 0, true},
        {Event::Write, 0, 1, yes, clock(1), x, two, 8, 0, true},
        {Event::Write, 0, 2, yes, clock(2), flag, one, 8, 0, true},
        {Event::Read, 1, 3, yes, clock(3), flag, seen, 8, 0, true, zero},
        {Event::Read, 1, 4, active, clock(4), x, read, 8, 0, true, zero}};
    if (competing)
      ledger.events.push_back({Event::Write, 2, 5, yes, clock(5), flag, one, 8, 0, true});
    concurrency::sequentiallyConsistent(t, ledger);
    std::string formula;
    s.dump(formula);
    assert((formula.find("sc_source") != std::string::npos) == competing);
    auto check = [&](encode::Term value) {
      auto query = t.land(active, t.eq(read, value));
      return encode::checked(s, s.checkSatAssuming({t.queryTerm(query)}));
    };
    assert(check(two) == camada::CheckResult::SAT);
    for (auto value : {zero, one})
      assert(check(value) == (competing ? camada::CheckResult::SAT : camada::CheckResult::UNSAT));
  }
  // Repeated symbolic RMW blocks select snapshot encoding. Every byte
  // sees the preceding instruction, never its own clock's writes.
  {
    camada::BitwuzlaSolver s;
    encode::Terms t(s);
    Events ledger;
    auto addr = t.symbol("addr", s.mkBVSort(64));
    auto correct = t.boolean(true);
    int regions[2];
    for (unsigned region = 0; region < 2; ++region) {
      for (unsigned i = 0; i < 8; ++i) {
        auto clock = t.symbol("clock_" + std::to_string(i + region * 8), s.mkBVSort(64));
        for (unsigned j = 0; j < 4; ++j) {
          unsigned n = i * 4 + j + region * 32;
          auto old = t.symbol("old_" + std::to_string(n), s.mkBVSort(40));
          auto at = t.add(addr, t.bv(j, 64));
          ledger.events.push_back({Event::RMW, 0, n, t.boolean(true), clock, at,
                                   t.bv(n + 4, 40), 40, 0, true, t.bv(j + region * 32, 40), old, &regions[region]});
          correct = t.land(correct, t.eq(old, t.bv(n, 40)));
        }
      }
    }
    concurrency::sequentiallyConsistent(t, ledger);
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(correct)})) ==
           camada::CheckResult::SAT);
    assert(encode::checked(s, s.checkSatAssuming({t.queryTerm(t.lnot(correct))})) ==
           camada::CheckResult::UNSAT);
  }
}
