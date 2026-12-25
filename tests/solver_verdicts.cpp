// Non-incremental solving keeps a violation it found and never reports one
// the solver's model does not show, whatever a later query answers.
// Incremental solving asks the solver nothing about a constant unwinding check
// under --incremental-bmc. The checks one model violates share one
// solver::Model.
#undef NDEBUG
#include "solver/joint_query.h"
#include "solver/model.h"
#include "solver/solver.h"
#include <camada/solvers/bitwuzlasolver.h>
#include <cassert>
#include <new>
#include <thread>
#include <vector>

using namespace vereda;
using solver::Status;
using solver::Verdict;

namespace {
// Bitwuzla that answers unknown from the unknownFrom-th check on, and whose
// model, with noModel, satisfies no term asked about.
struct Faulty : camada::BitwuzlaSolver {
  static inline unsigned checksMade = 0, unknownFrom = ~0u, renewals = 0;
  static inline bool noModel = false;
  void renewImpl() override {
    ++renewals;
    camada::BitwuzlaSolver::renewImpl();
  }
  camada::CheckResult checkImpl() override {
    return ++checksMade >= unknownFrom ? camada::CheckResult::UNKNOWN
                                       : camada::BitwuzlaSolver::checkImpl();
  }
  camada::SMTResult<bool> getBoolImpl(const camada::SMTExprRef &e) override {
    return noModel ? camada::SMTResult<bool>(false) : camada::BitwuzlaSolver::getBoolImpl(e);
  }
};

// Bitwuzla that counts its checkSatAssuming calls.
struct Counting : camada::BitwuzlaSolver {
  static inline unsigned calls = 0;
  unsigned renewals = 0;
  unsigned constraints = 0;
  void addConstraintImpl(const camada::SMTExprRef &e) override {
    ++constraints;
    camada::BitwuzlaSolver::addConstraintImpl(e);
  }
  bool unknown = false;
  camada::SMTExprRef firstAssumption;
  camada::CheckResult checkSatAssumingImpl(const std::vector<camada::SMTExprRef> &a) override {
    if (!firstAssumption && a.size() == 1)
      firstAssumption = a.front();
    ++calls;
    return unknown ? camada::CheckResult::UNKNOWN
                   : camada::BitwuzlaSolver::checkSatAssumingImpl(a);
  }
  void renewImpl() override {
    ++renewals;
    camada::BitwuzlaSolver::renewImpl();
  }
};

// A solver, its terms, and two checks: x == 1, then x == 2 of the given property.
struct Query {
  camada::SMTSolverRef s{new Faulty()};
  encode::Terms t{*s};
  checks::Checks checks;
  explicit Query(checks::Property second) {
    encode::Term x = t.symbol("x", s->mkBVSort(32));
    checks.push_back({checks::Property::Assertion, {}, "", "", 1, t.eq(x, t.bv(1, 32))});
    checks.push_back({second, {}, "", "", 2, t.eq(x, t.bv(2, 32))});
  }
};

Verdict decide(Query &q, bool all) {
  bool used;
  return solver::decideNonIncremental(
      q.t, q.checks, all, /*skipUnwindModel=*/false,
      [](const checks::Check &, solver::Model &) {}, used);
}
} // namespace

// Each step has a fresh term manager. Equality of the numbered graphs must
// preserve aliases across assertions and the assumption, even after pop.
static void repeatedStep() {
  solver::ProofRound round(true);
  for (auto name : {"left", "right"}) {
    auto backend = solver::create(camada::SolverKind::Bitwuzla, true, true);
    assert(backend);
    auto &s = **backend;
    encode::Terms t(s);
    auto x = t.symbol(name, s.mkBVSort(8));
    auto y = t.symbol("independent", s.mkBVSort(8));
    auto zero = t.bv(0, 8);
    auto check = [&](encode::Term value) {
      checks::Checks claims{{checks::Property::Assertion, {}, "claim", "", 1,
                             t.eq(value, zero)}};
      return solver::decide(t, claims, false, false, [](const auto &, solver::Model &) {}).kind;
    };
    s.push();
    s.addConstraint(t.solverTerm(t.lnot(t.eq(x, zero))));
    assert(check(x) == Verdict::Safe);
    assert(check(y) == Verdict::Violated);
    s.pop();
    assert(check(x) == Verdict::Violated);
  }
  assert(round.hits() == 1);
}

int main() {
  repeatedStep();
  // The static-proof path must preserve unavailable-backend errors without
  // constructing a solver merely to ask whether this build supports it.
  for (auto kind : {camada::SolverKind::Bitwuzla, camada::SolverKind::Z3,
                    camada::SolverKind::CVC5, static_cast<camada::SolverKind>(-1)}) {
    auto created = solver::create(kind);
    assert(bool(created) == solver::available(kind));
    if (!created)
      llvm::consumeError(created.takeError());
  }

  // A join needed only for replay must survive release of the walk tables.
  // Materialize a shared guard once, without visiting a discarded sibling.
  {
    struct Joins : Counting {
      unsigned count = 0;
      camada::SMTExprRef mkAndImpl(const camada::SMTExprRef &a,
                                   const camada::SMTExprRef &b) override {
        ++count;
        return Counting::mkAndImpl(a, b);
      }
      camada::SMTExprRef mkOrImpl(const camada::SMTExprRef &a,
                                  const camada::SMTExprRef &b) override {
        ++count;
        return Counting::mkOrImpl(a, b);
      }
    } s;
    encode::Terms t(s);
    auto x = t.symbol("join_x", s.mkBoolSort());
    auto y = t.symbol("join_y", s.mkBoolSort());
    auto z = t.symbol("join_z", s.mkBoolSort());
    auto [both, either] = [&] {
      auto deferred = t.deferJoins();
      auto both = t.land(x, y);
      (void)t.lor(x, y);
      return std::pair(both, t.lor(both, z));
    }();
    assert(s.count == 0 && either.isBool() && !either.isBV() && !t.isLiteral(either));
    (void)t.land(y, z);
    assert(s.count == 1);
    t.releaseWalkTables();
    auto query = t.solverTerm(either);
    assert(s.count == 3);
    assert(s.checkSatAssuming({query, s.mkNot(t.solverTerm(z)),
                               s.mkNot(t.solverTerm(both))}) == camada::CheckResult::UNSAT);
    assert(s.checkSatAssuming({query, t.solverTerm(z)}) == camada::CheckResult::SAT);
    assert(s.count == 3);
  }

  // Only marked queries suppress automatic renewal, including an incomplete
  // search. Forced and later-phase renewal discard that state, while keeping
  // global constraints and all existing term handles valid.
  for (auto answer : {camada::CheckResult::SAT, camada::CheckResult::UNSAT,
                      camada::CheckResult::UNKNOWN}) {
    Counting s;
    encode::Terms t(s);
    auto x = t.symbol("x", s.mkBVSort(32));
    auto seven = t.eq(x, t.bv(7, 32)), eight = t.eq(x, t.bv(8, 32));
    t.addConstraint(seven);
    t.renew(/*force=*/false);
    assert(s.renewals == 1);
    assert(s.checkSatAssuming({t.solverTerm(seven)}) == camada::CheckResult::SAT);
    t.renew(/*force=*/false);
    assert(s.renewals == 2);
    s.unknown = answer == camada::CheckResult::UNKNOWN;
    t.preserveQueryState();
    auto query = answer == camada::CheckResult::UNSAT ? eight : seven;
    assert(s.checkSatAssuming({t.solverTerm(query)}) == answer);
    t.releaseWalkTables();
    t.renew(/*force=*/false);
    assert(s.renewals == 2);
    t.renew();
    assert(s.renewals == 3);
    t.renew(/*force=*/false);
    assert(s.renewals == 4);
    s.unknown = false;
    assert(s.checkSatAssuming({t.solverTerm(eight)}) == camada::CheckResult::UNSAT);
  }

  // A retained walk query lets the first claim use an assumption. A
  // negative or inconclusive probe still leaves the full ordered phase.
  // Renewing the solver or asking for all checks keeps grouped solving.
  enum Probe { Satisfiable, Excluded, Inconclusive, Renewed, AllChecks };
  for (auto mode : {Satisfiable, Excluded, Inconclusive, Renewed, AllChecks}) {
    Counting s;
    encode::Terms t(s);
    auto x = t.symbol("x", s.mkBVSort(32));
    auto first = t.eq(x, t.bv(1, 32)), second = t.eq(x, t.bv(2, 32));
    t.preserveQueryState();
    assert(s.checkSatAssuming({t.solverTerm(second)}) == camada::CheckResult::SAT);
    if (mode == Excluded)
      t.addConstraint(t.lnot(first));
    s.unknown = mode == Inconclusive;
    if (mode == Renewed)
      t.renew();
    bool all = mode == AllChecks, probe = !all && mode != Renewed;
    Counting::calls = 0;
    s.firstAssumption = {};
    checks::Checks checks{{checks::Property::Assertion, {}, "", "", 1, first},
                          {checks::Property::Assertion, {}, "", "", 2, second}};
    bool used = false;
    auto v = solver::decideNonIncremental(t, checks, all, false,
        [](const auto &, solver::Model &) {}, used);
    assert(used && v.kind == Verdict::Violated);
    assert(Counting::calls == (probe ? 1 : 0));
    if (probe)
      assert(s.firstAssumption && *s.firstAssumption == *t.solverTerm(first));
    if (!all)
      assert(v.check == &checks[mode == Excluded ? 1 : 0]);
    assert(v.status[0] == (mode == Excluded ? Status::Holds : Status::Fails));
    assert(v.status[1] == (all || mode == Excluded ? Status::Fails : Status::NotChecked));
  }

  // A relaxed model may violate a check that only holds in the chain.
  // It cannot certify the bound or be reported as a counterexample.
  for (bool incremental : {false, true}) {
    Counting s;
    encode::Terms t(s);
    auto order = t.symbol("order", s.mkBoolSort());
    t.setChainOrder(order, [&] { t.addConstraint(t.lnot(order)); });
    checks::Checks checks{{checks::Property::Unwinding, {}, "", "", 1, t.boolean(true)},
                          {checks::Property::Assertion, {}, "", "", 2, t.lnot(order)}};
    checks.front().boundCut = true;
    bool used = false;
    auto report = [](const checks::Check &, solver::Model &) {};
    auto v = incremental ? solver::decide(t, checks, false, true, report)
                         : solver::decideNonIncremental(t, checks, false, true, report, used);
    if (used)
      t.renew();
    assert(v.deferred && !solver::dischargeDeferred(t, checks, v));
    assert(v.deferred && v.status[1] == Status::NotChecked);
    t.releaseChainOrder();
    v = solver::decide(t, checks, false, true, report);
    assert(v.kind == Verdict::Violated && v.check == &checks[1]);
  }

  // A chain probe may report its first SAT model. After UNSAT or UNKNOWN
  // both temporary assertions must be gone. In particular a later failure
  // in chain order must not hide an earlier failure in exact order.
  // A safe phase needs just the probe and the exact query. An open bound
  // can instead defer the proof without materializing the exact layout.
  enum ChainProbe { Hit, Later, Reverse, Retry, Safe, Fixed, Open, ReverseOpen };
  for (auto mode : {Hit, Later, Reverse, Retry, Safe, Fixed, Open, ReverseOpen}) {
    struct Trial : Counting {
      bool inconclusive = false;
      unsigned attempts = 0;
      camada::CheckResult checkImpl() override {
        if (++attempts == 1 && inconclusive)
          return camada::CheckResult::UNKNOWN;
        return camada::BitwuzlaSolver::checkImpl();
      }
    } s;
    encode::Terms t(s);
    auto x = t.symbol("x", s.mkBVSort(32));
    auto first = t.eq(x, t.bv(1, 32)), second = t.eq(x, t.bv(2, 32));
    auto order = t.symbol("order", s.mkBoolSort());
    t.preserveQueryState();
    t.setChainOrder(order, [&] { t.addConstraint(t.lnot(order)); });
    if (mode == Reverse || mode == ReverseOpen)
      t.addConstraint(t.implies(order, second));
    if (mode == Safe || mode == Fixed || mode == Open)
      t.addConstraint(t.eq(x, t.bv(3, 32)));
    if (mode == Later)
      t.addConstraint(t.lnot(first));
    s.inconclusive = mode == Retry;
    checks::Checks checks{{checks::Property::Assertion, {}, "", "", 1, first},
                          {checks::Property::Assertion, {}, "", "", 2, second}};
    if (mode == Open || mode == ReverseOpen) {
      checks.push_back({checks::Property::Unwinding, {}, "", "", 3, t.boolean(true)});
      checks.back().boundCut = true;
    }
    bool used = false;
    auto v = solver::decideNonIncremental(t, checks, false, mode != Fixed,
        [](const auto &, solver::Model &) {}, used);
    if (mode == Safe || mode == Fixed) {
      assert(used && v.kind == Verdict::Safe && !v.deferred);
      assert(v.status[0] == Status::Holds && v.status[1] == Status::Holds);
      assert(s.attempts == 2 && !t.hasDeferredFreeOrder());
      continue;
    }
    if (mode == Open) {
      assert(used && v.kind == Verdict::Violated && v.deferred && v.check == &checks[2]);
      assert(v.status[0] == Status::NotChecked && v.status[1] == Status::NotChecked);
      assert(s.attempts == 2 && t.hasDeferredFreeOrder());
      t.renew();
      s.unknown = true;
      assert(!solver::dischargeDeferred(t, checks, v));
      assert(v.deferred && v.status[0] == Status::NotChecked);
      s.unknown = false;
      assert(solver::dischargeDeferred(t, checks, v));
      assert(!v.deferred && t.hasDeferredFreeOrder());
      assert(v.status[0] == Status::Holds && v.status[1] == Status::Holds);
      assert(v.status[2] == Status::Fails && v.check == &checks[2]);
      continue;
    }
    assert(used && v.kind == Verdict::Violated && !v.deferred);
    // Once the probe misses, both claims can fail in exact order under
    // Reverse and Retry: either model is the verdict. No claim is proved
    // on the way to a violation.
    bool later = mode == Later || (mode != Hit && v.check == &checks[1]);
    assert(v.check == &checks[later ? 1 : 0]);
    assert(v.status[0] == (later ? Status::NotChecked : Status::Fails));
    assert(v.status[1] == (later ? Status::Fails : Status::NotChecked));
    if (mode == Retry)
      assert(t.hasDeferredFreeOrder());
    if (mode == Hit)
      assert(s.attempts == 1 && s.renewals == 1);
    else
      assert(s.attempts > 1 && s.renewals >= 2);
  }

  // The assertion fails; the unwinding phase, on a renewed solver, answers
  // unknown. The failure stands and the unwinding assertion is not checked.
  {
    Faulty::checksMade = 0;
    Faulty::unknownFrom = 2;
    Query q(checks::Property::Unwinding);
    Verdict v = decide(q, /*all=*/true);
    assert(Faulty::renewals == 1);
    assert(v.kind == Verdict::Violated && v.check == &q.checks[0]);
    assert(v.status[0] == Status::Fails && v.status[1] == Status::NotChecked);
  }
  // Satisfiable, but the model violates neither check: that is no failure.
  for (bool all : {false, true}) {
    Faulty::checksMade = 0;
    Faulty::unknownFrom = ~0u;
    Faulty::noModel = true;
    Query q(checks::Property::Assertion);
    Verdict v = decide(q, all);
    assert(v.kind == Verdict::Unknown);
    assert(v.status[0] == Status::NotChecked && v.status[1] == Status::NotChecked);
  }

  // The child finds a real model but dies after the parent accepts its
  // offer. Force the interruption before the first assumption can finish,
  // then require exactly that assumption again with the callback disabled.
  for (bool excludeFirst : {false, true}) {
    struct Interrupted : Counting {
      pid_t parent = getpid();
      camada::SMTExprRef stopped;
      camada::CheckResult checkSatAssumingImpl(
          const std::vector<camada::SMTExprRef> &a) override {
        if (getpid() == parent) {
          if (!stopped) {
            stopped = a.front();
            assert(solver::JointQuery::active);
            while (!solver::JointQuery::active->poll())
              std::this_thread::yield();
            return camada::CheckResult::UNKNOWN;
          }
          assert(!solver::JointQuery::active);
          if (!firstAssumption)
            assert(*stopped == *a.front());
        }
        return Counting::checkSatAssumingImpl(a);
      }
    } s;
    Counting::calls = 0;
    encode::Terms t(s);
    auto x = t.symbol("x", s.mkBVSort(32));
    auto zero = t.eq(x, t.bv(0, 32));
    if (excludeFirst)
      t.addConstraint(t.lnot(zero));
    checks::Checks checks{{checks::Property::Assertion, {}, "", "", 1, zero},
                          {checks::Property::Assertion, {}, "", "", 2, t.lnot(zero)}};
    unsigned reports = 0;
    auto v = solver::decide(t, checks, false, true, [&](const auto &, solver::Model &) {
      if (getpid() != s.parent) {
        if (excludeFirst)
          throw std::bad_alloc(); // child catches it and exits zero without an index
        std::_Exit(1);
      }
      ++reports;
    }, {}, /*parallelWitness=*/true);
    assert(v.kind == Verdict::Violated && v.check == &checks[excludeFirst ? 1 : 0]);
    assert(v.status[0] == (excludeFirst ? Status::Holds : Status::Fails));
    assert(v.status[1] == (excludeFirst ? Status::Fails : Status::NotChecked));
    assert(reports == 1 && Counting::calls == (excludeFirst ? 2 : 1));
  }

  // Inspect the query itself so this regression is independent of how
  // long the solver takes to bit-blast the other arm (#1415).
  for (bool constrained : {false, true}) {
    Counting s;
    Counting::calls = 0;
    encode::Terms t(s);
    auto x = t.symbol("x", s.mkBVSort(32)), y = t.symbol("y", s.mkBVSort(32));
    auto left = t.lnot(t.eq(x, t.bv(0, 32)));
    auto range = t.land(t.ugt(y, t.bv(4, 32)), t.ult(y, t.bv(7, 32)));
    auto first = t.land(left, range);
    if (constrained)
      t.addConstraint(t.lnot(range));
    checks::Checks checks;
    checks.push_back({checks::Property::Assertion, {}, "", "", 1, first});
    checks.push_back({checks::Property::Assertion, {}, "", "", 2,
                      t.land(left, t.eq(t.mul(y, y), t.bv(3, 32)))});
    checks.push_back({checks::Property::Assertion, {}, "", "", 3,
                      t.land(t.lnot(left), t.eq(y, t.bv(7, 32)))});
    auto v = solver::decide(t, checks, false, true, [](const auto &, solver::Model &) {});
    assert(s.firstAssumption && *s.firstAssumption == *t.solverTerm(first));
    assert(v.kind == Verdict::Violated);
    assert(v.check == &checks[constrained ? 2 : 0]);
    assert(v.status[0] == (constrained ? Status::Holds : Status::Fails));
    assert(v.status[1] == (constrained ? Status::Holds : Status::NotChecked));
    assert(Counting::calls == (constrained ? 3 : 1));
  }

  // Under --incremental-bmc, an unwinding check that folds to true fails
  // without a solver call, which would put Bitwuzla in its incremental mode
  // before the first real query (#380); without the flag the solver is asked.
  {
    unsigned reported = 0;
    Counting::calls = 0;
    camada::SMTSolverRef s{new Counting()};
    encode::Terms t{*s};
    checks::Checks checks;
    checks.push_back({checks::Property::Unwinding, {}, "", "", 0, t.boolean(true)});
    auto report = [&](const checks::Check &, solver::Model &) { ++reported; };
    Verdict v = solver::decide(t, checks, false, true, report);
    assert(Counting::calls == 0);
    assert(v.kind == Verdict::Violated);
    assert(v.check == &checks[0]);
    assert(v.status[0] == Status::Fails);
    assert(reported == 1);

    Counting::calls = 0;
    reported = 0;
    v = solver::decide(t, checks, false, false, report);
    assert(Counting::calls == 1);
    assert(v.kind == Verdict::Violated);
    assert(v.check == &checks[0]);
    assert(v.status[0] == Status::Fails);
    assert(reported == 1);

    Counting::calls = 0;
    reported = 0;
    checks.push_back({checks::Property::Unwinding, {}, "", "", 1, t.boolean(true)});
    v = solver::decide(t, checks, true, true, report);
    assert(Counting::calls == 0);
    assert(v.kind == Verdict::Violated);
    assert(v.check == &checks[0]);
    assert(v.status[0] == Status::Fails);
    assert(v.status[1] == Status::Fails);
    assert(reported == 2);
  }

  // An ordinary joined claim is learned only as a whole and in the
  // current solver scope. The postcondition alone may still fail.
  for (bool pop : {false, true}) {
    Counting s;
    encode::Terms t(s);
    auto p = t.symbol("p", s.mkBoolSort()), q = t.symbol("q", s.mkBoolSort());
    auto x = t.symbol("x", s.mkBVSort(8)), y = t.symbol("y", s.mkBVSort(8));
    auto guard = t.lor(p, q);
    auto failed = t.eq(t.ite(p, x, y), t.bv(0, 8));
    auto claim = t.land(guard, failed);
    assert(t.symbolicJoin(claim));
    assert(!t.symbolicJoin(t.land(p, failed)));
    assert(!t.symbolicJoin(t.land(guard, t.eq(x, y))));
    auto changing = t.ult(t.ite(p, x, y), t.ite(q, x, y));
    assert(!t.symbolicJoin(t.land(guard, changing)));
    auto concrete = t.ite(p, t.bv(1, 8), t.ite(q, t.bv(2, 8), t.bv(3, 8)));
    assert(!t.symbolicJoin(t.land(guard, t.ult(concrete, t.bv(2, 8)))));
    if (pop) s.push();
    s.addConstraint(t.solverTerm(t.lnot(guard)));
    unsigned before = s.constraints;
    checks::Checks checks{{checks::Property::Assertion, {}, "", "", 0, claim}};
    auto check = [&](bool incremental) {
      return solver::decide(t, checks, false, incremental, [](const auto &, solver::Model &) {});
    };
    s.unknown = true;
    assert(check(true).kind == Verdict::Unknown);
    s.unknown = false;
    assert(check(false).kind == Verdict::Safe);
    checks[0].property = checks::Property::Unwinding;
    assert(check(true).kind == Verdict::Safe);
    checks[0].property = checks::Property::Assertion;
    // A distinct sibling prevents ordinary learning for the whole phase.
    auto sibling = t.land(guard, t.lnot(failed));
    assert(t.symbolicJoin(sibling));
    checks.push_back({checks::Property::Assertion, {}, "", "", 1, sibling});
    assert(check(true).kind == Verdict::Safe);
    assert(s.constraints == before);
    checks.pop_back();
    assert(check(true).kind == Verdict::Safe);
    assert(s.constraints == before + 1);
    assert(s.checkSatAssuming({t.solverTerm(failed)}) == camada::CheckResult::SAT);
    if (pop)
      s.pop();
    else
      t.renew();
    before = s.constraints;
    assert(check(true).kind == Verdict::Violated);
    assert(s.constraints == before);
    // A temporary chain can exclude the claim, but exact order can fail.
    t.setChainOrder(t.lnot(guard), [&] { t.addConstraint(guard); });
    assert(check(true).kind == Verdict::Violated);
  }

  // A failed postcondition applies to every incoming path. A satisfying
  // path must leave a model of the original claim, including that condition.
  for (unsigned n : {3u, 4u, 16u, 17u}) {
    for (bool sat : {false, true}) {
      Counting::calls = 0;
      camada::SMTSolverRef s{new Counting()};
      encode::Terms t{*s};
      auto x = t.symbol("x", s->mkBVSort(8)), y = t.symbol("y", s->mkBVSort(8));
      auto path = [&](unsigned i) { return t.eq(x, t.bv(i, 8)); };
      auto paths = path(0);
      for (unsigned i = 1; i < n; ++i)
        paths = t.lor(paths, path(i));
      auto failed = t.lnot(t.lor(t.eq(x, y), t.eq(y, t.bv(255, 8))));
      auto claim = t.land(paths, failed);
      t.addConstraint(path(n - 1));
      s->push();
      s->addConstraint(t.solverTerm(t.eq(y, t.bv(sat ? 254 : 255, 8))));
      checks::Checks checks{{checks::Property::Assertion, {}, "", "", 0, claim}};
      bool reported = false;
      auto v = solver::decide(t, checks, false, true, [&](const auto &, solver::Model &) {
        auto value = s->getBool(t.solverTerm(claim));
        assert(value && value.value());
        reported = true;
      });
      assert(reported == sat);
      assert(v.status[0] == (sat ? Status::Fails : Status::Holds));
      if (!sat)
        assert(Counting::calls == (n >= 4 && n <= 16 ? n : 1));
      if (!sat && n == 4) {
        // A later bound can add a path and reach a new violation while
        // the old claim remains impossible under the retained constraints.
        auto next = t.lor(claim, path(n - 1));
        checks[0].violated = next;
        auto later = solver::decide(t, checks, false, true, [&](const auto &, solver::Model &) {
          assert(s->getBool(t.solverTerm(next)).value());
        });
        assert(later.status[0] == Status::Fails);
      }
      s->pop();
      // Dropping the premise must drop its consequence too: exactly the
      // original claim can now fail, with x still fixed on the last path.
      assert(s->checkSatAssuming({t.solverTerm(claim)}) == camada::CheckResult::SAT);
    }
  }

  // Non-incremental single-property solving reports a claim that the model
  // of the phase's disjunction violates, with no further query: a search for
  // a lower failing claim would have to prove the claims before it (#2662).
  {
    struct Narrowing : camada::BitwuzlaSolver {
      unsigned checks = 0, pushDepth = 0, maxPushDepth = 0;
      camada::CheckResult checkImpl() override {
        ++checks;
        return camada::BitwuzlaSolver::checkImpl();
      }
      void pushImpl(unsigned nscopes) override {
        pushDepth += nscopes;
        if (pushDepth > maxPushDepth)
          maxPushDepth = pushDepth;
        camada::BitwuzlaSolver::pushImpl(nscopes);
      }
      void popImpl(unsigned nscopes) override {
        pushDepth -= nscopes;
        camada::BitwuzlaSolver::popImpl(nscopes);
      }
    };

    auto *raw = new Narrowing();
    camada::SMTSolverRef s{raw};
    encode::Terms t{*s};
    encode::Term x = t.symbol("x", s->mkBVSort(32));
    t.addConstraint(t.uge(x, t.bv(6, 32)));
    checks::Checks checks;
    for (unsigned i = 0; i < 16; ++i)
      checks.push_back({checks::Property::Assertion, {}, "", "", i, t.eq(x, t.bv(i, 32))});

    size_t reportedIdx = ~size_t(0);
    bool modelMatches = false;
    bool used = false;
    Verdict v = solver::decideNonIncremental(
        t, checks, /*all=*/false, /*skipUnwindModel=*/false,
        [&](const checks::Check &c, solver::Model &) {
          reportedIdx = &c - checks.data();
          auto b = s->getBool(t.solverTerm(c.violated));
          modelMatches = b && b.value();
        },
        used);
    assert(used);
    assert(v.kind == Verdict::Violated);
    assert(reportedIdx >= 6 && reportedIdx < 16);
    assert(v.check == &checks[reportedIdx]);
    assert(modelMatches);
    assert(raw->checks == 1 && raw->maxPushDepth == 0);
    for (size_t i = 0; i < 16; ++i)
      assert(v.status[i] == (i == reportedIdx ? Status::Fails : Status::NotChecked));
  }
  // Under all, the three checks one model violates get the same Model, whose
  // values are that model's (#559).
  for (bool incremental : {false, true}) {
    camada::SMTSolverRef s{new camada::BitwuzlaSolver()};
    encode::Terms t{*s};
    encode::Term x = t.symbol("x", s->mkBVSort(32));
    checks::Checks checks;
    checks.push_back({checks::Property::Assertion, {}, "", "", 1, t.eq(x, t.bv(1, 32))});
    checks.push_back({checks::Property::Assertion, {}, "", "", 2, t.ult(x, t.bv(2, 32))});
    checks.push_back({checks::Property::Assertion, {}, "", "", 3, t.ugt(x, t.bv(0, 32))});
    t.addConstraint(t.eq(x, t.bv(1, 32)));
    std::vector<solver::Model *> models;
    auto seen = [&](solver::Model &m) {
      models.push_back(&m);
      const llvm::APInt *value = m.value(x);
      assert(value && *value == 1);
    };
    bool used;
    Verdict v =
        incremental
            ? solver::decide(t, checks, true, false,
                             [&](const checks::Check &, solver::Model &m) { seen(m); })
            : solver::decideNonIncremental(
                  t, checks, true, false,
                  [&](const checks::Check &, solver::Model &m) { seen(m); }, used);
    assert(v.kind == Verdict::Violated);
    assert(v.status[0] == Status::Fails && v.status[1] == Status::Fails &&
           v.status[2] == Status::Fails);
    assert(models.size() == 3 && models[0] == models[1] && models[1] == models[2]);
  }
  // refuteRemaining refutes independent mutually exclusive checks individually,
  // sweeps checks violated by the same model without extra queries, preserves
  // holding checks, and never marks an UNKNOWN check Fails.
  {
    Counting s;
    encode::Terms t(s);
    encode::Term x = t.symbol("x", s.mkBVSort(32));
    t.addConstraint(t.ult(x, t.bv(4, 32)));
    checks::Checks checks;
    checks.push_back({checks::Property::Assertion, {}, "", "", 1, t.eq(x, t.bv(1, 32))}); // 0: already Fails
    checks.push_back({checks::Property::Assertion, {}, "", "", 2, t.eq(x, t.bv(2, 32))}); // 1: independent SAT
    checks.push_back({checks::Property::Assertion, {}, "", "", 3, t.ugt(x, t.bv(0, 32))}); // 2: swept by model x==2
    checks.push_back({checks::Property::Assertion, {}, "", "", 4, t.eq(x, t.bv(9, 32))}); // 3: holds (UNSAT)
    checks.push_back({checks::Property::Assertion, {}, "", "", 5, t.eq(x, t.bv(3, 32))}); // 4: independent SAT
    checks.push_back({checks::Property::Assertion, {}, "", "", 6, t.eq(x, t.bv(3, 32))}); // 5: duplicate of 4
    checks.push_back({checks::Property::Assertion, {}, "", "", 7, t.boolean(false)});     // 6: constant false
    Verdict v;
    v.status.assign(checks.size(), Status::NotChecked);
    v.status[0] = Status::Fails;
    Counting::calls = 0;
    std::vector<size_t> subset = {0, SIZE_MAX, 1, 2, 3, 4, 5, 6};
    solver::refuteRemaining(t, checks, v, subset);
    assert(v.status[0] == Status::Fails);
    assert(v.status[1] == Status::Fails);
    assert(v.status[2] == Status::Fails);
    assert(v.status[3] == Status::Holds);
    assert(v.status[4] == Status::Fails);
    assert(v.status[5] == Status::Fails);
    assert(v.status[6] == Status::Holds);
    // Queries made: 1 (SAT, sweeps 2), 3 (UNSAT), 4 (SAT, sweeps 5).
    assert(Counting::calls == 3);

    // UNKNOWN never marks a check Fails.
    Verdict u;
    u.status.assign(checks.size(), Status::NotChecked);
    s.unknown = true;
    Counting::calls = 0;
    solver::refuteRemaining(t, checks, u, {1, 4, 5});
    assert(u.status[1] == Status::NotChecked);
    assert(u.status[4] == Status::NotChecked);
    assert(u.status[5] == Status::NotChecked);
    // 5 shares 4's violated term, so only 1 and 4 are queried.
    assert(Counting::calls == 2);
  }
  // A loop cut must not hide unsupported coverage, regardless of insertion
  // order or solver mode. A real counterexample still takes precedence.
  for (bool incremental : {false, true})
    for (bool all : {false, true})
      for (bool bug : {false, true}) {
        Counting s;
        encode::Terms t(s);
        checks::Checks checks;
        checks.push_back({checks::Property::Unwinding, {}, "loop cut", "", 0, t.boolean(true)});
        checks.back().boundCut = true;
        checks.push_back({checks::Property::Unwinding, {}, "unsupported coverage", "", 0,
                          t.boolean(true)});
        checks.push_back({checks::Property::Assertion, {}, "assertion", "", 1, t.boolean(bug)});
        std::vector<size_t> reports;
        auto report = [&](const checks::Check &c, solver::Model &) {
          reports.push_back(&c - checks.data());
        };
        bool used = false;
        Verdict v = incremental ? solver::decide(t, checks, all, true, report)
                                : solver::decideNonIncremental(t, checks, all, true, report, used);
        assert(v.kind == Verdict::Violated);
        assert(v.check == &checks[bug ? 2 : 1]);
        assert(v.status[0] == (all ? Status::Fails : Status::NotChecked));
        assert(v.status[1] == (all || !bug ? Status::Fails : Status::NotChecked));
        assert(v.status[2] == (bug ? Status::Fails : Status::Holds));
        // Asserted queries skip the callback for constant unwinding failures.
        if (!incremental)
          assert(used == bug);
        std::vector<size_t> expected;
        if (bug)
          expected.push_back(2);
        if (incremental && (all || !bug))
          expected.push_back(1);
        if (incremental && all)
          expected.push_back(0);
        assert(reports == expected);
      }
}
