#include "solver/solver.h"
#include "solver/joint_query.h"
#include <llvm/ADT/ScopeExit.h>
#include <llvm/Support/raw_ostream.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <camada/camadafeatures.h>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/SmallVector.h>
#if CAMADA_HAVE_BITWUZLA
#include <camada/solvers/bitwuzlasolver.h>
#endif

using namespace llvm;

namespace vereda::solver {

#if CAMADA_HAVE_BITWUZLA
namespace {
using Assumptions = std::vector<camada::SMTExprRef>;

// A relaxed SAT answer is usable only when its model satisfies every omitted
// separation. Each refinement adds valid layout constraints, so an UNSAT
// answer is already sound and every SAT answer below has a complete layout.
bool refineStackLayout(encode::Terms &t, Assumptions *order) {
  if (t.separationsEager() || t.separations().empty()) return false;
  Model model(t.solver(), t);
  SmallVector<size_t, 8> bad;
  SmallVector<encode::Terms::Separation, 0> pairs(t.separations());
  for (size_t i = 0; i < pairs.size(); ++i) {
    const auto &p = pairs[i];
    const APInt *guard = model.value(p.guard);
    if (!guard) {
      t.flushSeparations();
      return true;
    }
    if (guard->isZero()) continue;
    const APInt *begin = model.value(p.begin), *end = model.value(p.end),
                *otherBegin = model.value(p.otherBegin), *otherEnd = model.value(p.otherEnd);
    if (!begin || !end || !otherBegin || !otherEnd) {
      t.flushSeparations();
      return true;
    }
    if (!end->ult(*otherBegin) && !otherEnd->ult(*begin))
      bad.push_back(i);
  }
  // Finish reading this model before the first assertion invalidates it.
  if (pairs.size() != t.separations().size()) {
    t.flushSeparations();
    return true;
  }
  if (std::getenv("VEREDA_TRACE_QUERIES"))
    outs() << "[INFO] Solver layout pairs: " << pairs.size() << " checked, "
           << bad.size() << " violated\n";
  // Several relaxed stack ranges can receive the same base. If there
  // are more collisions than ranges, try a chain of the ranges under
  // assumptions before encoding every pair. This only suggests a model.
  if (order && bad.size() > 1) {
    SmallDenseSet<const void *, 16> seen;
    SmallVector<std::pair<encode::Term, encode::Term>> ranges;
    auto add = [&](encode::Term begin, encode::Term end) {
      if (seen.insert(begin.id()).second)
        ranges.emplace_back(begin, end);
    };
    for (size_t i : bad) {
      add(pairs[i].otherBegin, pairs[i].otherEnd);
      add(pairs[i].begin, pairs[i].end);
    }
    if (ranges.size() > 1 && ranges.size() < bad.size()) {
      for (size_t i = 1; i < ranges.size(); ++i)
        order->push_back(t.solverTerm(t.ult(ranges[i - 1].second, ranges[i].first)));
      return true;
    }
  }
  for (size_t i : bad)
    t.addConstraint(t.separationConstraint(pairs[i]));
  return !bad.empty();
}

// Bitwuzla with bv-cnf-scope=permanent. Each checkSatAssuming pushes a level
// for its assumption. Under the default, adaptive, the clauses that define the
// AIG nodes a check needs mostly take that level, so they carry its activation
// literal and go at the pop, to be encoded again by the next check that needs
// them. Permanent adds them at level 0 and keeps them; only the clause that
// asserts the assumption takes the level. Keeping them cannot change an
// answer: each defines a fresh variable from its inputs. Measured in
// docs/survey/2026-11-23-what-the-decrement-test-s-solve-depends-on.md.
struct Bitwuzla : camada::BitwuzlaSolver {
  bool incremental;
  bool inductionStep;
  bool traceQueries = std::getenv("VEREDA_TRACE_QUERIES") != nullptr;
  uint64_t querySerial = 0;
  bool assumedCheck = false;
  Assumptions *suggestedOrder = nullptr;
  Bitwuzla(bool incremental, bool inductionStep)
      : incremental(incremental), inductionStep(inductionStep) {
    reset(); // configureOptions applies only from here on
    throwOnAbort();
    if (!inductionStep)
      encode::Terms::setLayoutValidator(*this, [this](encode::Terms &t) {
        return refineStackLayout(t, suggestedOrder);
      });
  }
  ~Bitwuzla() override { encode::Terms::setLayoutValidator(*this, {}); }
  camada::CheckResult checkLayouts(const Assumptions *inputs) {
    Assumptions order;
    bool triedOrder = false;
    auto callerAssumptions = LastAssumptions;
    uint64_t timeout = TimeoutMs;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);
    auto restore = scope_exit([&] {
      TimeoutMs = timeout;
      assumedCheck = false;
      LastAssumptions = std::move(callerAssumptions);
      suggestedOrder = nullptr;
    });
    unsigned refinements = 0;
    for (;;) {
      if (timeout) {
        auto now = std::chrono::steady_clock::now();
        if (now >= deadline) {
          ModelAvailable = false;
          noteUnknownReason(camada::UnknownReason::Timeout);
          return camada::CheckResult::UNKNOWN;
        }
        TimeoutMs = std::max<int64_t>(1, std::chrono::duration_cast<
            std::chrono::milliseconds>(deadline - now).count());
      }
      auto begin = traceQueries ? std::chrono::steady_clock::now()
                                : std::chrono::steady_clock::time_point{};
      ModelAvailable = false;
      bool speculative = !order.empty();
      assumedCheck = inputs || speculative;
      camada::CheckResult result;
      if (assumedCheck) {
        Assumptions query;
        if (inputs) query = *inputs;
        query.insert(query.end(), order.begin(), order.end());
        LastAssumptions = query;
        result = BitwuzlaSolver::checkSatAssumingImpl(query);
        order.clear();
      } else {
        result = BitwuzlaSolver::checkImpl();
      }
      if (traceQueries)
        outs() << "[INFO] Solver backend seconds: " << std::chrono::duration<double>(
            std::chrono::steady_clock::now() - begin).count() << "\n";
      // An order that fails to produce a model proves nothing. Retry
      // the original query so its answer and unsat core remain exact.
      if (result != camada::CheckResult::SAT) {
        if (speculative) continue;
        return result;
      }
      // The native backend has a model now. Camada's outer check wrapper
      // publishes this flag only after this hook returns; validation needs
      // its ordinary guarded getters while still inside the hook.
      ModelAvailable = true;
      begin = traceQueries ? std::chrono::steady_clock::now()
                           : std::chrono::steady_clock::time_point{};
      suggestedOrder = triedOrder ? nullptr : &order;
      bool refined = encode::Terms::refineSolverLayouts(*this);
      suggestedOrder = nullptr;
      triedOrder |= !order.empty();
      if (traceQueries)
        outs() << "[INFO] Solver layout validation seconds: " << std::chrono::duration<double>(
            std::chrono::steady_clock::now() - begin).count() << "\n";
      if (!refined) return result;
      if (traceQueries)
        outs() << "[INFO] Solver layout refinement: " << ++refinements << "\n";
    }
  }
  camada::CheckResult checkImpl() override {
    // A backend may implement an assumption check by calling checkImpl.
    // Its outer loop must reissue the assumptions on every refinement.
    if (assumedCheck) return BitwuzlaSolver::checkImpl();
    return checkLayouts(nullptr);
  }
  camada::CheckResult checkSatAssumingImpl(
      const std::vector<camada::SMTExprRef> &assumptions) override {
    // Adding a refinement invalidates Camada's last-query metadata. Keep
    // independent inputs for every retry and restore the caller's core map.
    const auto originalAssumptions = assumptions;
    const auto serial = ++querySerial;
    const auto started = traceQueries ? std::chrono::steady_clock::now()
                                      : std::chrono::steady_clock::time_point{};
    if (traceQueries) {
      outs() << "[INFO] Solver query begin: " << (inductionStep ? "step" : "base")
             << " #" << serial << " assumptions=" << assumptions.size() << "\n";
      outs().flush();
    }
    auto finished = scope_exit([&] {
      if (traceQueries) {
        const auto elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - started).count();
        outs() << "[INFO] Solver query end: " << (inductionStep ? "step" : "base")
               << " #" << serial << " seconds=" << elapsed << "\n";
        outs().flush();
      }
    });
    auto ask = [&] { return checkLayouts(&originalAssumptions); };
    // Camada uses this hook for deadlines. Leave an armed deadline alone.
    if (!JointQuery::active || TimeoutMs)
      return ask();
    bitwuzla_set_termination_callback(context(), [](void *state) -> int32_t {
      return static_cast<JointQuery *>(state)->poll();
    }, JointQuery::active);
    auto disconnect = scope_exit([&] {
      bitwuzla_set_termination_callback(context(), nullptr, nullptr);
    });
    return ask();
  }
  void configureOptions(BitwuzlaOptions *o) override {
    if (inductionStep)
      bitwuzla_set_option(o, BITWUZLA_OPT_PP_VARIABLE_SUBST_NORM_EQ, 0);
    if (incremental)
      bitwuzla_set_option_mode(o, BITWUZLA_OPT_BV_CNF_SCOPE, "permanent");
  }
};
} // namespace

void throwOnAbort() {
  bitwuzla_set_abort_callback(+[](const char *msg) {
    throw Unsupported((encode::SolverAborted + StringRef(msg).rtrim()).str());
  });
}
#else
void throwOnAbort() {}
#endif

bool available(camada::SolverKind kind) {
  switch (kind) {
#if CAMADA_HAVE_BITWUZLA
  case camada::SolverKind::Bitwuzla:
#endif
#if CAMADA_HAVE_Z3
  case camada::SolverKind::Z3:
#endif
#if CAMADA_HAVE_CVC5
  case camada::SolverKind::CVC5:
#endif
    return true;
  default:
    return false;
  }
}

Expected<camada::SMTSolverRef> create(camada::SolverKind kind, bool incremental, bool inductionStep) {
  switch (kind) {
#if CAMADA_HAVE_BITWUZLA
  case camada::SolverKind::Bitwuzla:
    return camada::SMTSolverRef(new Bitwuzla(incremental, inductionStep));
#endif
#if CAMADA_HAVE_Z3
  case camada::SolverKind::Z3:
    return camada::createZ3Solver();
#endif
#if CAMADA_HAVE_CVC5
  case camada::SolverKind::CVC5:
    return camada::createCVC5Solver();
#endif
  default:
    return createStringError(inconvertibleErrorCode(),
                             "this camada was built without that solver");
  }
}

// Balanced tree of ORs so a phase with many checks stays logarithmic in depth.
static camada::SMTExprRef disjunction(camada::SMTSolver &s, ArrayRef<camada::SMTExprRef> exprs) {
  if (exprs.size() == 1)
    return exprs[0];
  size_t mid = exprs.size() / 2;
  return s.mkOr(disjunction(s, exprs.take_front(mid)), disjunction(s, exprs.drop_front(mid)));
}

// Solve each incoming path with the same failed postcondition. A model of
// any part violates the original claim; all parts must be UNSAT to prove it.
static camada::CheckResult checkJoined(encode::Terms &t, const encode::Term &claim,
                                       const camada::SMTExprRef &expr, size_t incrementalClaims,
                                       JointQuery &joint, size_t &winner) {
  auto &s = t.solver();
  auto ask = [&](const camada::SMTExprRef &assumption) {
    auto r = s.checkSatAssuming(t.withChainOrder({assumption}));
    // An offer interrupts this exact assumption, possibly just one path
    // of a split claim. A child that dies before delivering its index
    // leaves no answer. Resume sequential solving at the interrupted path.
    if (r == camada::CheckResult::UNKNOWN && joint.interrupted() && !joint.accept(winner))
      r = s.checkSatAssuming(t.withChainOrder({assumption}));
    return encode::checked(s, r);
  };
  bool chained = t.hasDeferredFreeOrder();
  SmallVector<encode::Term, 16> paths;
  if (incrementalClaims)
    if (encode::Term failed = t.joinedFailure(claim, paths)) {
      for (const auto &path : paths) {
        auto r = ask(t.solverTerm(t.land(path, failed)));
        if (r == camada::CheckResult::SAT || winner != SIZE_MAX)
          return r;
        if (r == camada::CheckResult::UNKNOWN)
          return ask(expr);
      }
      // Each UNSAT answer discharges its assumption. The constraints in
      // this scope therefore entail !expr. Assert it at the same scope:
      // adding constraints at the next bound preserves that implication,
      // popping this scope removes the lemma, and renewal only replays
      // Terms' recorded constraints. This solver-local lemma is not replayed.
      // Under the chain order the answers only entail chainOrder => !expr,
      // which releasing the chain order makes vacuous.
      auto lemma = s.mkNot(expr);
      if (chained)
        lemma = s.mkOr(s.mkNot(t.solverTerm(t.chainOrder())), lemma);
      s.addConstraint(lemma);
      return camada::CheckResult::UNSAT;
    }
  // Reuse the proof of the whole guarded claim at later incremental
  // joins. An UNSAT answer with a retractable order would only prove a
  // conditional lemma. Keep this one solver-local so pop and renewal drop
  // it together with the premises, just as for the split paths above.
  auto result = ask(expr);
  if (incrementalClaims == 1 && !chained && result == camada::CheckResult::UNSAT &&
      t.symbolicJoin(claim))
    s.addConstraint(s.mkNot(expr));
  return result;
}

Verdict decide(encode::Terms &t, const checks::Checks &checks, bool all, bool incrementalBMC,
               function_ref<void(const checks::Check &, Model &)> violated,
               function_ref<size_t(size_t, Model &)> selectViolation, bool parallelWitness) {
  camada::SMTSolver &s = t.solver();
  // Assertions first, then unwinding assertions, as ESBMC's incremental BMC:
  // a bug within the bound is reported even where a loop is not unwound.
  Verdict v;
  v.status.assign(checks.size(), Status::NotChecked);

  struct Group {
    camada::SMTExprRef expr;
    SmallVector<size_t, 1> indices;
  };

  // Under incremental BMC (single property), an open bound cut advances to the
  // next bound without claiming safety. Try all phases under the retractable
  // chain order first and release full free order only when no check fails
  // under the chain order.
  const bool deferAcrossPhases = incrementalBMC && !all && t.hasDeferredFreeOrder();
  std::vector<size_t> chainHolds;
  auto clearChainHolds = [&] {
    for (size_t idx : chainHolds)
      if (v.status[idx] == Status::Holds)
        v.status[idx] = Status::NotChecked;
    chainHolds.clear();
  };
  // A failure of anything but a bound cut stands only if the checks before
  // it that held under the chain order alone also hold in the exact order:
  // one exact query rechecks them, and another gives the failure's model
  // back. Otherwise redo every phase in the exact order, which reports the
  // failure sequential exact solving reports.
  bool redo = false;
  auto mustRedo = [&](size_t idx) {
    if (checks[idx].boundCut)
      return false;
    SmallVector<camada::SMTExprRef, 16> held;
    for (size_t j : chainHolds)
      if (v.status[j] == Status::Holds)
        held.push_back(t.solverTerm(checks[j].violated));
    chainHolds.clear();
    if (held.empty())
      return false;
    t.releaseChainOrder();
    redo = encode::checked(s, s.checkSatAssuming({disjunction(s, held)})) !=
               camada::CheckResult::UNSAT ||
           encode::checked(s, s.checkSatAssuming({t.solverTerm(checks[idx].violated)})) !=
               camada::CheckResult::SAT;
    return redo;
  };
  // Before any other early return, a Holds seen only under the chain order
  // goes back to NotChecked and the verdict is reported as deferred.
  auto settle = [&] {
    v.deferred = llvm::any_of(chainHolds, [&](size_t j) {
      return v.status[j] == Status::Holds;
    });
    clearChainHolds();
  };

  for (int pass = 0; pass < 2; ++pass) {
    bool deferredPass = pass == 0 && deferAcrossPhases;
    if (pass == 1) {
      if (!redo && (!deferAcrossPhases || !t.hasDeferredFreeOrder()))
        break;
      if (std::exchange(redo, false)) {
        v.status.assign(checks.size(), Status::NotChecked);
        v.kind = Verdict::Safe;
        v.check = nullptr;
        chainHolds.clear();
      }
      clearChainHolds();
      t.releaseChainOrder();
    }

  // Check unsupported coverage before bound cuts: a larger bound cannot
  // discharge it, even when another path also reaches a loop cut.
  for (unsigned phase : {0u, 1u, 2u}) {
    bool unwinding = phase != 0;
    auto inPhase = [&](const checks::Check &c) {
      return (c.isUnwinding() ? (c.boundCut ? 2u : 1u) : 0u) == phase;
    };
    JointQuery joint;
    auto markFailure = [&](size_t idx) {
      v.status[idx] = Status::Fails;
      v.kind = Verdict::Violated;
      v.check = &checks[idx];
      // As in sequential solving, omit constant-false checks after idx
      // in this phase. Earlier unchecked groups retain their status.
      for (size_t j = idx + 1; j < checks.size(); ++j)
        if (inPhase(checks[j]))
          v.status[j] = Status::NotChecked;
    };
    auto reportFirst = [&](size_t idx) {
      Model model(s, t);
      model.assumeTrue(checks[idx].violated);
      if (selectViolation && !unwinding)
        idx = selectViolation(idx, model);
      markFailure(idx);
      violated(checks[idx], model);
    };

    std::vector<Group> groups;
    DenseMap<const void *, size_t> byId;
    for (size_t i = 0; i < checks.size(); ++i) {
      const checks::Check &check = checks[i];
      if (check.baseCandidate != SIZE_MAX || !inPhase(check) ||
          v.status[i] != Status::NotChecked)
        continue;
      if (t.isFalse(check.violated)) {
        v.status[i] = Status::Holds;
        continue;
      }
      // As in decideNonIncremental: a constant failure needs no solver call,
      // and a call would switch Bitwuzla to its incremental mode.
      if (unwinding && incrementalBMC && t.isTrue(check.violated)) {
        if (!all) {
          if (mustRedo(i))
            break;
          reportFirst(i);
          settle();
          return v;
        }
        v.status[i] = Status::Fails;
        if (!v.check) {
          v.kind = Verdict::Violated;
          v.check = &checks[i];
        }
        Model model(s, t);
        violated(checks[i], model);
        continue;
      }
      auto [it, fresh] = byId.try_emplace(check.violated.id(), groups.size());
      if (fresh)
        groups.push_back({t.solverTerm(check.violated), {i}});
      else
        groups[it->second].indices.push_back(i);
    }

    // Retaining an ordinary proof can slow down sibling claims in this
    // phase. Count distinct program claims before runPhase moves groups
    // or reduces them to a smaller set for rechecking.
    const size_t incrementalClaims = incrementalBMC && !unwinding ? groups.size() : 0;
    auto checkIndividuallyPhase = [&](ArrayRef<Group> rem) -> bool {
      for (const Group &g : rem) {
        size_t winner = SIZE_MAX;
        if (std::getenv("VEREDA_TRACE_QUERIES")) {
          const auto &check = checks[g.indices[0]];
          outs() << "[INFO] Solver claim: " << check.comment << " at "
                 << check.loc.str() << "\n";
          outs().flush();
        }
        auto result = checkJoined(t, checks[g.indices[0]].violated, g.expr,
                                  incrementalClaims, joint, winner);
        if (winner != SIZE_MAX) {
          markFailure(winner);
          return true;
        }
        switch (result) {
        case camada::CheckResult::SAT: {
          if (!all) {
            if (!mustRedo(g.indices[0]))
              reportFirst(g.indices[0]);
            return true;
          }
          Model model(s, t);
          for (size_t idx : g.indices) {
            v.status[idx] = Status::Fails;
            if (!v.check) {
              v.kind = Verdict::Violated;
              v.check = &checks[idx];
            }
            violated(checks[idx], model);
          }
          break;
        }
        case camada::CheckResult::UNSAT:
          for (size_t idx : g.indices) {
            v.status[idx] = Status::Holds;
            if (t.hasDeferredFreeOrder())
              chainHolds.push_back(idx);
          }
          break;
        case camada::CheckResult::UNKNOWN:
          if (!v.check) {
            v.kind = Verdict::Unknown;
            v.check = &checks[g.indices[0]];
            v.detail = "solver answered unknown: " + s.reasonUnknownDetail();
          }
          return true;
        }
      }
      return false;
    };

    // Always keep the same individual assumptions and order as sequential
    // BMC. A joint OR alone can block even the first counterexample by
    // bit-blasting unrelated cones (#1415). Search it in a snapshot only
    // for opposite branches, and only while the primary solve is pending.
    auto runPhase = [&](std::vector<Group> pendingGroups) -> bool {
      if (!all) {
        if (parallelWitness && incrementalBMC && !unwinding && pendingGroups.size() > 1) {
          SmallVector<encode::Term, 16> guards;
          for (const Group &g : pendingGroups)
            guards.push_back(checks[g.indices.front()].violated);
          if (t.oppositeBranches(guards) && joint.start()) {
            try {
              // The parent may pass a check that holds only under the chain
              // order while this search runs; a model in the exact order
              // reports a failure sequential exact solving could report.
              t.releaseChainOrder();
              SmallVector<camada::SMTExprRef, 16> exprs;
              for (const Group &g : pendingGroups)
                exprs.push_back(g.expr);
              if (s.checkSatAssuming({disjunction(s, exprs)}) ==
                  camada::CheckResult::SAT) {
                for (const Group &g : pendingGroups) {
                  if (auto value = s.getBool(g.expr); value && value.value()) {
                    joint.offer();
                    reportFirst(g.indices.front());
                    outs().flush();
                    joint.finish(v.check - checks.data());
                  }
                }
              }
            } catch (...) {
              // No result from the optional search is a proof.
            }
            std::_Exit(0);
          }
        }
        return checkIndividuallyPhase(pendingGroups);
      }

      while (!pendingGroups.empty()) {
        if (pendingGroups.size() == 1)
          return checkIndividuallyPhase(pendingGroups);
        std::vector<camada::SMTExprRef> exprs;
        exprs.reserve(pendingGroups.size());
        for (const Group &g : pendingGroups)
          exprs.push_back(g.expr);
        switch (encode::checked(s, s.checkSatAssuming(t.withChainOrder({disjunction(s, exprs)})))) {
        case camada::CheckResult::UNSAT:
          for (const Group &g : pendingGroups)
            for (size_t idx : g.indices) {
              v.status[idx] = Status::Holds;
              if (t.hasDeferredFreeOrder())
                chainHolds.push_back(idx);
            }
          pendingGroups.clear();
          break;
        case camada::CheckResult::SAT: {
          std::vector<size_t> failed;
          std::vector<Group> next;
          for (Group &g : pendingGroups) {
            if (auto b = s.getBool(g.expr); b && b.value()) {
              failed.insert(failed.end(), g.indices.begin(), g.indices.end());
            } else {
              next.push_back(std::move(g));
            }
          }
          if (failed.empty())
            return checkIndividuallyPhase(next);
          std::sort(failed.begin(), failed.end());
          Model model(s, t);
          for (size_t idx : failed) {
            v.status[idx] = Status::Fails;
            if (!v.check) {
              v.kind = Verdict::Violated;
              v.check = &checks[idx];
            }
            violated(checks[idx], model);
          }
          pendingGroups = std::move(next);
          break;
        }
        case camada::CheckResult::UNKNOWN:
          return checkIndividuallyPhase(pendingGroups);
        }
      }
      return false;
    };

    bool usedChain = t.hasDeferredFreeOrder();
    if (redo || runPhase(groups)) {
      if (redo)
        break;
      settle();
      return v;
    }
    if (!deferredPass && usedChain && t.hasDeferredFreeOrder()) {
      chainHolds.clear();
      std::vector<Group> recheck;
      for (Group &g : groups) {
        if (v.status[g.indices.front()] == Status::Holds) {
          for (size_t idx : g.indices)
            v.status[idx] = Status::NotChecked;
          recheck.push_back(std::move(g));
        }
      }
      if (!recheck.empty()) {
        t.releaseChainOrder();
        if (runPhase(std::move(recheck)))
          return v;
      }
    }
  }
    if (!redo && (!deferredPass || chainHolds.empty()))
      break;
  }
  return v;
}

void refuteRemaining(encode::Terms &t, const checks::Checks &checks, Verdict &verdict,
                     ArrayRef<size_t> subset) {
  camada::SMTSolver &s = t.solver();
  DenseMap<const void *, Status> byId;
  for (size_t i : subset) {
    if (i == SIZE_MAX || i >= checks.size())
      continue;
    // A SAT model is also used to evaluate the other candidate checks.
    t.observeLayout(checks[i].violated);
    if (verdict.status[i] != Status::NotChecked) {
      byId.try_emplace(checks[i].violated.id(), verdict.status[i]);
    } else if (t.isFalse(checks[i].violated)) {
      verdict.status[i] = Status::Holds;
      byId.try_emplace(checks[i].violated.id(), Status::Holds);
    }
  }
  for (size_t i : subset) {
    if (i == SIZE_MAX || i >= checks.size() || verdict.status[i] != Status::NotChecked)
      continue;
    const encode::Term &violated = checks[i].violated;
    if (auto it = byId.find(violated.id()); it != byId.end()) {
      if (it->second != Status::NotChecked)
        verdict.status[i] = it->second;
      continue;
    }
    bool usedChain = t.hasDeferredFreeOrder();
    auto res = encode::checked(s, s.checkSatAssuming(t.withChainOrder({t.solverTerm(violated)})));
    if (res == camada::CheckResult::UNSAT && usedChain && t.hasDeferredFreeOrder()) {
      t.releaseChainOrder();
      res = encode::checked(s, s.checkSatAssuming({t.solverTerm(violated)}));
    }
    switch (res) {
    case camada::CheckResult::SAT: {
      verdict.status[i] = Status::Fails;
      byId[violated.id()] = Status::Fails;
      Model model(s, t);
      model.assumeTrue(violated);
      for (size_t j : subset) {
        if (j == SIZE_MAX || j >= checks.size() || verdict.status[j] != Status::NotChecked)
          continue;
        if (const APInt *v = model.value(checks[j].violated); v && v->isOne()) {
          verdict.status[j] = Status::Fails;
          byId[checks[j].violated.id()] = Status::Fails;
        }
      }
      break;
    }
    case camada::CheckResult::UNSAT:
      verdict.status[i] = Status::Holds;
      byId[violated.id()] = Status::Holds;
      break;
    case camada::CheckResult::UNKNOWN:
      byId[violated.id()] = Status::NotChecked;
      break;
    }
  }
}

Verdict decideNonIncremental(encode::Terms &t, const checks::Checks &checks, bool all,
                             bool skipUnwindModel,
                             function_ref<void(const checks::Check &, Model &)> violated,
                             bool &solverUsed,
                             function_ref<size_t(size_t, Model &)> selectViolation) {
  Verdict v;
  v.status.assign(checks.size(), Status::NotChecked);
  solverUsed = false;

  struct Group {
    camada::SMTExprRef expr;
    SmallVector<size_t, 1> indices;
  };

  const bool deferAcrossPhases = skipUnwindModel && !all && t.hasDeferredFreeOrder();
  std::vector<size_t> chainHolds;
  auto clearChainHolds = [&] {
    for (size_t idx : chainHolds)
      if (v.status[idx] == Status::Holds)
        v.status[idx] = Status::NotChecked;
    chainHolds.clear();
  };
  // As in decide(): a failure other than a bound cut after a Holds seen
  // only under the chain order stands only after an exact recheck of those,
  // else every phase is redone in the exact order; any other early return
  // drops such Holds and reports the verdict deferred.
  bool redo = false;
  auto mustRedo = [&](size_t idx) {
    if (checks[idx].boundCut)
      return false;
    SmallVector<camada::SMTExprRef, 16> held;
    for (size_t j : chainHolds)
      if (v.status[j] == Status::Holds)
        held.push_back(t.solverTerm(checks[j].violated));
    chainHolds.clear();
    if (held.empty())
      return false;
    // This solver asserts chainOrder; a fresh one replays only Terms'.
    auto exact = [&](camada::SMTExprRef query) {
      t.renew();
      t.releaseChainOrder();
      t.solver().addConstraint(query);
      return encode::checked(t.solver(), t.solver().check());
    };
    redo = exact(disjunction(t.solver(), held)) != camada::CheckResult::UNSAT ||
           exact(t.solverTerm(checks[idx].violated)) != camada::CheckResult::SAT;
    return redo;
  };
  auto settle = [&] {
    v.deferred = llvm::any_of(chainHolds, [&](size_t j) {
      return v.status[j] == Status::Holds;
    });
    clearChainHolds();
  };

  for (int pass = 0; pass < 2; ++pass) {
    bool deferredPass = pass == 0 && deferAcrossPhases;
    if (pass == 1) {
      if (!redo && (!deferAcrossPhases || !t.hasDeferredFreeOrder()))
        break;
      if (std::exchange(redo, false)) {
        v.status.assign(checks.size(), Status::NotChecked);
        v.kind = Verdict::Safe;
        v.check = nullptr;
        chainHolds.clear();
      }
      clearChainHolds();
      t.releaseChainOrder();
    }

  // Check unsupported coverage before bound cuts: a larger bound cannot
  // discharge it, even when another path also reaches a loop cut.
  for (unsigned phase : {0u, 1u, 2u}) {
    bool unwinding = phase != 0;
    auto inPhase = [&](const checks::Check &c) {
      return (c.isUnwinding() ? (c.boundCut ? 2u : 1u) : 0u) == phase;
    };
    auto reportFirst = [&](size_t idx, bool callViolated) {
      Model model(t.solver(), t);
      if (callViolated) {
        model.assumeTrue(checks[idx].violated);
        if (selectViolation && !unwinding)
          idx = selectViolation(idx, model);
      }
      v.status[idx] = Status::Fails;
      v.kind = Verdict::Violated;
      v.check = &checks[idx];
      for (size_t j = idx + 1; j < checks.size(); ++j)
        if (inPhase(checks[j]))
          v.status[j] = Status::NotChecked;
      if (callViolated)
        violated(checks[idx], model);
    };

    std::vector<size_t> pending;
    for (size_t i = 0; i < checks.size(); ++i) {
      if (checks[i].baseCandidate != SIZE_MAX || !inPhase(checks[i]) ||
          v.status[i] != Status::NotChecked)
        continue;
      if (t.isFalse(checks[i].violated)) {
        v.status[i] = Status::Holds;
        continue;
      }
      if (unwinding && skipUnwindModel && t.isTrue(checks[i].violated)) {
        if (!all) {
          if (mustRedo(i))
            goto exact;
          reportFirst(i, /*callViolated=*/false);
          settle();
          return v;
        }
        v.status[i] = Status::Fails;
        if (!v.check) {
          v.kind = Verdict::Violated;
          v.check = &checks[i];
        }
        continue;
      }
      pending.push_back(i);
    }

    // A violation already found stands; an unknown answer only leaves the
    // remaining checks unchecked, as in decide().
    auto unknown = [&](size_t idx, std::string detail) {
      if (!v.check) {
        v.kind = Verdict::Unknown;
        v.check = &checks[idx];
        v.detail = std::move(detail);
      }
      settle();
      return v;
    };

    while (!pending.empty()) {
      // A later query must not see the disjunction an earlier one asserted.
      if (solverUsed)
        t.renew();
      camada::SMTSolver &s = t.solver();
      std::vector<Group> groups;
      DenseMap<const void *, size_t> byId;
      for (size_t idx : pending) {
        const checks::Check &check = checks[idx];
        auto [it, fresh] = byId.try_emplace(check.violated.id(), groups.size());
        if (fresh)
          groups.push_back({t.solverTerm(check.violated), {idx}});
        else
          groups[it->second].indices.push_back(idx);
      }
      auto exprs = [](ArrayRef<Group> gs) {
        std::vector<camada::SMTExprRef> es;
        for (const Group &g : gs)
          es.push_back(g.expr);
        return es;
      };
      auto violatedInModel = [&](const Group &g) {
        auto b = s.getBool(g.expr);
        return b && b.value();
      };
      // The first of gs, whose disjunction was satisfied, the model violates;
      // a lone one needs no evaluating.
      auto firstViolated = [&](ArrayRef<Group> gs) {
        return gs.size() == 1 ? gs.begin() : llvm::find_if(gs, violatedInModel);
      };
      bool usedChain = t.hasDeferredFreeOrder();
      // Try the earliest claim before bit-blasting the whole phase. On a
      // retained walk solver a temporary assumption keeps useful clauses.
      auto probeFirst = [&]() -> camada::CheckResult {
        if (!usedChain)
          return encode::checked(s, s.checkSatAssuming({groups.front().expr}));
        // With a deferred order, assert both the order and the claim on a
        // fresh solver so preprocessing can simplify the layout under the
        // claim. Only SAT under this stronger order is conclusive. Discard
        // both assertions on a miss before checking every group again.
        t.renew();
        s.addConstraint(t.solverTerm(t.chainOrder()));
        s.addConstraint(groups.front().expr);
        auto result = encode::checked(s, s.check());
        if (result == camada::CheckResult::SAT)
          return result;
        t.renew();
        // After UNSAT a later chain failure would need an exact check of
        // the first group (mustRedo), and proving the phase requires exact
        // order too. Go straight to that order unless a bound cut can still
        // defer the proof. Never carry the probe's UNSAT into exact order.
        auto pendingCut = [&](const checks::Check &c) {
          return c.boundCut && c.baseCandidate == SIZE_MAX && !t.isFalse(c.violated);
        };
        if (result == camada::CheckResult::UNSAT &&
            (!deferredPass || llvm::none_of(checks, pendingCut))) {
          t.releaseChainOrder();
          usedChain = false;
        }
        // The probe cannot prove the group in exact order, even when
        // usedChain is now false. Keep it out of the UNSAT reuse below.
        return camada::CheckResult::UNKNOWN;
      };
      if (!all && !unwinding && groups.size() > 1 && t.hasPreservedQueryState()) {
        camada::CheckResult probed = probeFirst();
        if (probed == camada::CheckResult::SAT) {
          solverUsed = true;
          size_t first = groups.front().indices.front();
          if (mustRedo(first))
            goto exact;
          reportFirst(first, /*callViolated=*/true);
          settle();
          return v;
        }
        if (probed == camada::CheckResult::UNSAT && !usedChain) {
          solverUsed = true;
          for (size_t idx : groups.front().indices)
            v.status[idx] = Status::Holds;
          llvm::erase_if(pending, [&](size_t idx) { return v.status[idx] == Status::Holds; });
          s.addConstraint(s.mkNot(groups.front().expr));
          groups.erase(groups.begin());
          if (groups.empty())
            break;
        }
      }
      if (usedChain)
        s.addConstraint(t.solverTerm(t.chainOrder()));
      s.addConstraint(disjunction(s, exprs(groups)));
      solverUsed = true;

      switch (encode::checked(s, s.check())) {
      case camada::CheckResult::UNSAT:
        if (!deferredPass && usedChain && t.hasDeferredFreeOrder()) {
          t.releaseChainOrder();
          break;
        }
        for (size_t idx : pending) {
          v.status[idx] = Status::Holds;
          if (usedChain)
            chainHolds.push_back(idx);
        }
        pending.clear();
        break;
      case camada::CheckResult::SAT: {
        if (!all) {
          ArrayRef<Group> phase(groups);
          const Group *first = firstViolated(phase);
          if (first == phase.end())
            return unknown(pending[0], "the solver's model violates no check");
          // Search for the lowest failing check. Groups are
          // in index order, so binary search over [lo, hi) for an earlier
          // failing group: each slice's disjunction implies the one asserted,
          // and popping after each step keeps the solver at push depth 1.
          size_t lo = 0, hi = first - phase.begin();
          bool needModel = false;
          while (lo < hi) {
            size_t mid = lo + (hi - lo + 1) / 2;
            ArrayRef<Group> slice = phase.slice(lo, mid - lo);
            s.push();
            s.addConstraint(disjunction(s, exprs(slice)));
            camada::CheckResult earlierResult = encode::checked(s, s.check());
            if (earlierResult == camada::CheckResult::SAT) {
              const Group *earlier = firstViolated(slice);
              if (earlier == slice.end()) {
                s.pop();
                return unknown(pending[0], "the solver's model violates no check");
              }
              first = earlier;
              hi = first - phase.begin();
              if (lo == hi) {
                needModel = false;
                break;
              }
              s.pop();
              needModel = true;
            } else {
              // Unsatisfiable: the disjunction already asserted covers slice,
              // so none of those groups can fail anywhere; unknown says nothing.
              if (earlierResult == camada::CheckResult::UNSAT) {
                for (const Group &g : slice)
                  for (size_t idx : g.indices) {
                    v.status[idx] = Status::Holds;
                    if (usedChain)
                      chainHolds.push_back(idx);
                  }
                s.pop();
                lo = mid;
                needModel = true;
              } else {
                s.pop();
                needModel = true;
                break;
              }
            }
          }
          if (needModel) {
            s.addConstraint(first->expr);
            if (encode::checked(s, s.check()) != camada::CheckResult::SAT)
              return unknown(first->indices[0],
                             "solver answered unknown: " + s.reasonUnknownDetail());
          }
          if (mustRedo(first->indices[0]))
            goto exact;
          reportFirst(first->indices[0], /*callViolated=*/true);
          settle();
          return v;
        }
        std::vector<size_t> failed, next;
        for (const Group &g : groups) {
          std::vector<size_t> &to = groups.size() == 1 || violatedInModel(g) ? failed : next;
          to.insert(to.end(), g.indices.begin(), g.indices.end());
        }
        if (failed.empty())
          return unknown(pending[0], "the solver's model violates no check");
        std::sort(failed.begin(), failed.end());
        Model model(s, t);
        for (size_t idx : failed) {
          v.status[idx] = Status::Fails;
          if (!v.check) {
            v.kind = Verdict::Violated;
            v.check = &checks[idx];
          }
          violated(checks[idx], model);
        }
        pending = std::move(next);
        break;
      }
      case camada::CheckResult::UNKNOWN:
        return unknown(pending[0], "solver answered unknown: " + s.reasonUnknownDetail());
      }
    }
  }
  exact:
    if (!redo && (!deferredPass || chainHolds.empty()))
      break;
  }
  return v;
}

} // namespace vereda::solver
