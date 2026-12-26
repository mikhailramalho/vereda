#include "solver/solver.h"
#include "solver/joint_query.h"
#include <llvm/ADT/ScopeExit.h>
#include <llvm/Support/raw_ostream.h>

#include <algorithm>
#include <atomic>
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

static thread_local ProofRound *activeRound = nullptr;
static std::atomic<uint64_t> nextProofRoundGen{1};

ProofRound::ProofRound(bool enabled)
    : previous(activeRound), gen(nextProofRoundGen.fetch_add(1, std::memory_order_relaxed)) {
  activeRound = enabled ? this : nullptr;
}

ProofRound::~ProofRound() { activeRound = previous; }

uint64_t ProofRound::internPrefix(const std::string &prefix) {
  try {
    auto [it, inserted] = prefixes.emplace(prefix, nextPrefix);
    if (inserted)
      ++nextPrefix;
    return it->second;
  } catch (const std::bad_alloc &) {
    discard();
    return 0;
  }
}

bool ProofRound::lookup(uint64_t prefixId, const std::string &suffix) {
  auto it = proved.find(prefixId);
  if (it == proved.end() || !it->second.contains(suffix))
    return false;
  ++reused;
  return true;
}

void ProofRound::discard() {
  decltype(prefixes){}.swap(prefixes);
  decltype(proved){}.swap(proved);
  nextPrefix = 1;
  gen = nextProofRoundGen.fetch_add(1, std::memory_order_relaxed);
}

void ProofRound::remember(uint64_t prefixId, std::string suffix) {
  try {
    proved[prefixId].insert(std::move(suffix));
  } catch (const std::bad_alloc &) {
    discard();
  }
}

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
  size_t count = t.separations().size();
  size_t checkedPairs = 0;
  for (size_t i = 0; i < count; ++i) {
    if (t.separations()[i].asserted) continue;
    auto p = t.separations()[i];
    ++checkedPairs;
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
  if (count != t.separations().size()) {
    t.flushSeparations();
    return true;
  }
  if (std::getenv("VEREDA_TRACE_QUERIES"))
    outs() << "[INFO] Solver layout pairs: " << checkedPairs << " checked, "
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
      auto pair = t.separations()[i];
      add(pair.otherBegin, pair.otherEnd);
      add(pair.begin, pair.end);
    }
    if (ranges.size() > 1 && ranges.size() < bad.size()) {
      for (size_t i = 1; i < ranges.size(); ++i)
        order->push_back(t.solverTerm(t.ult(ranges[i - 1].second, ranges[i].first)));
      return true;
    }
  }
  for (size_t i : bad)
    t.assertSeparation(i);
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
// Only our induction adapters expose their assertion stacks.
struct Bitwuzla;
static thread_local DenseMap<camada::SMTSolver *, Bitwuzla *> steps;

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
    if (inductionStep)
      steps[this] = this;
    if (!inductionStep)
      encode::Terms::setLayoutValidator(
          *this, [this](encode::Terms &t) { return refineStackLayout(t, suggestedOrder); });
  }
  ~Bitwuzla() override {
    steps.erase(this);
    encode::Terms::setLayoutValidator(*this, {});
  }
  // Track original inputs. Backend preprocessing may rewrite the current
  // assertions using earlier substitutions. Steps can resume across bounds.
  Assumptions roots;
  std::vector<size_t> levels;
  size_t cachedRootsSize = 0;
  bool prefixInvalid = false;
  std::string prefixBody;
  DenseMap<uint64_t, uint64_t> prefixIds;
  uint64_t prefixEpoch = 0;
  ProofRound *cachedRound = nullptr;
  uint64_t cachedRoundGen = 0;
  uint64_t cachedPrefixEpoch = 0;
  uint64_t cachedPrefixId = 0;
  void clearPrefixCache() {
    cachedRootsSize = 0;
    prefixInvalid = false;
    prefixBody.clear();
    prefixIds.clear();
    ++prefixEpoch;
  }
  void addConstraintImpl(const camada::SMTExprRef &x) override {
    BitwuzlaSolver::addConstraintImpl(x);
    if (inductionStep)
      roots.push_back(x);
  }
  void pushImpl(unsigned n) override {
    BitwuzlaSolver::pushImpl(n);
    if (inductionStep)
      levels.insert(levels.end(), n, roots.size());
  }
  void renewImpl() override {
    levels.clear();
    roots.clear();
    clearPrefixCache();
    BitwuzlaSolver::renewImpl();
  }
  void resetImpl() override {
    levels.clear();
    roots.clear();
    clearPrefixCache();
    BitwuzlaSolver::resetImpl();
  }
  static void encodeVarint(std::string &out, uint64_t v) {
    while (v >= 128) {
      out.push_back(char(128 | (v & 127)));
      v >>= 7;
    }
    out.push_back(char(v));
  }
  static bool serializeTerms(ArrayRef<camada::SMTExprRef> terms, std::string &out,
                             const DenseMap<uint64_t, uint64_t> *baseIds,
                             DenseMap<uint64_t, uint64_t> &localIds,
                             uint64_t &nextId) {
    // get_children exports references in a borrowed buffer. Keep the
    // handles alive until traversal ends and release even on unsupported sorts.
    SmallVector<BitwuzlaTerm> owned;
    auto cleanup = scope_exit([&] {
      for (auto t : owned)
        bitwuzla_term_release(t);
    });
    SmallVector<BitwuzlaTerm> todo;
    auto put = [&](uint64_t v) { encodeVarint(out, v); };
    for (const auto &x : terms) {
      todo.push_back(static_cast<const camada::BitwExpr &>(*x).Expr);
      while (!todo.empty()) {
        auto a = todo.pop_back_val();
        uint64_t termId = bitwuzla_term_get_id(a);
        uint64_t mapped = 0;
        bool fresh = false;
        if (baseIds) {
          if (auto bit = baseIds->find(termId); bit != baseIds->end())
            mapped = bit->second;
          else {
            auto [it, ins] = localIds.try_emplace(termId, nextId);
            if (ins)
              ++nextId;
            mapped = it->second;
            fresh = ins;
          }
        } else {
          auto [it, ins] = localIds.try_emplace(termId, nextId);
          if (ins)
            ++nextId;
          mapped = it->second;
          fresh = ins;
        }
        put(fresh);
        put(mapped);
        if (!fresh)
          continue;
        if (bitwuzla_term_is_var(a))
          return false;
        put(bitwuzla_term_get_kind(a));
        auto sort = [&](BitwuzlaSort s) {
          auto drop = scope_exit([&] { bitwuzla_sort_release(s); });
          if (bitwuzla_sort_is_bool(s))
            put(0);
          else if (bitwuzla_sort_is_bv(s))
            put(bitwuzla_sort_bv_get_size(s));
          else
            return false;
          return true;
        };
        if (bitwuzla_term_is_fun(a)) {
          put(2);
          size_t arity;
          auto f = bitwuzla_term_get_sort(a);
          auto drop = scope_exit([&] { bitwuzla_sort_release(f); });
          auto ds = bitwuzla_sort_fun_get_domain_sorts(f, &arity);
          put(arity);
          bool valid = true;
          for (size_t i = 0; i < arity; ++i)
            valid &= sort(ds[i]);
          if (!valid)
            return false;
          if (!sort(bitwuzla_sort_fun_get_codomain(f)))
            return false;
        } else if (bitwuzla_term_is_array(a)) {
          put(1);
          if (!sort(bitwuzla_term_array_get_index_sort(a)) ||
              !sort(bitwuzla_term_array_get_element_sort(a)))
            return false;
        } else {
          put(0);
          if (!sort(bitwuzla_term_get_sort(a)))
            return false;
        }
        if (bitwuzla_term_is_value(a)) {
          StringRef v(bitwuzla_term_value_get_str(a));
          put(v.size());
          out += v;
        } else
          put(0);
        size_t n = 0;
        if (bitwuzla_term_is_indexed(a)) {
          auto params = bitwuzla_term_get_indices(a, &n);
          put(n);
          for (size_t i = 0; i < n; ++i)
            put(params[i]);
        } else
          put(0);
        auto args = bitwuzla_term_get_children(a, &n);
        put(n);
        for (size_t i = n; i; --i) {
          todo.push_back(args[i - 1]);
          owned.push_back(args[i - 1]);
        }
      }
    }
    return true;
  }
  // Serialize the entire asserted and assumed DAG in preorder, caching the
  // asserted roots prefix across sibling queries in the same scope.
  std::pair<uint64_t, std::string> canonical(ProofRound &round, const Assumptions &query) {
    if (TimeoutMs)
      return {0, {}};
    if (prefixInvalid)
      return {0, {}};
    if (cachedRootsSize < roots.size()) {
      uint64_t nextId = prefixIds.size();
      auto tail = ArrayRef<camada::SMTExprRef>(roots).drop_front(cachedRootsSize);
      if (!serializeTerms(tail, prefixBody, nullptr, prefixIds, nextId)) {
        clearPrefixCache();
        prefixInvalid = true;
        return {0, {}};
      }
      cachedRootsSize = roots.size();
      ++prefixEpoch;
    }
    uint64_t prefixId = 0;
    if (cachedRound == &round && cachedRoundGen == round.generation() &&
        cachedPrefixEpoch == prefixEpoch && cachedPrefixId != 0) {
      prefixId = cachedPrefixId;
    } else {
      std::string fullPrefix;
      fullPrefix.reserve(prefixBody.size() + 10);
      encodeVarint(fullPrefix, roots.size());
      fullPrefix += prefixBody;
      prefixId = round.internPrefix(fullPrefix);
      if (!prefixId)
        return {0, {}};
      cachedRound = &round;
      cachedRoundGen = round.generation();
      cachedPrefixEpoch = prefixEpoch;
      cachedPrefixId = prefixId;
    }
    std::string suffix;
    encodeVarint(suffix, query.size());
    DenseMap<uint64_t, uint64_t> queryIds;
    uint64_t nextId = prefixIds.size();
    if (!serializeTerms(query, suffix, &prefixIds, queryIds, nextId))
      return {0, {}};
    return {prefixId, std::move(suffix)};
  }
  void popImpl(unsigned n) override {
    if (inductionStep && n) {
      roots.resize(levels[levels.size() - n]);
      levels.resize(levels.size() - n);
      if (roots.size() < cachedRootsSize || prefixInvalid)
        clearPrefixCache();
    }
    BitwuzlaSolver::popImpl(n);
    encode::Terms::poppedLayoutScope(*this);
  }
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
    auto query = t.withChainOrder({assumption});
#if CAMADA_HAVE_BITWUZLA
    // Return only to the claim checker. A hit has no backend model or
    // assumption core, and must still obey the driver's chain-order retry.
    uint64_t prefixId = 0;
    std::string suffix;
    if (activeRound && !JointQuery::active)
      if (auto *step = steps.lookup(&s)) {
        try {
          std::tie(prefixId, suffix) = step->canonical(*activeRound, query);
        } catch (const std::bad_alloc &) {
          step->clearPrefixCache();
          activeRound->discard();
        }
        if (prefixId && activeRound->lookup(prefixId, suffix))
          return camada::CheckResult::UNSAT;
      }
#endif
    auto r = s.checkSatAssuming(query);
#if CAMADA_HAVE_BITWUZLA
    if (r == camada::CheckResult::UNSAT && prefixId)
      activeRound->remember(prefixId, std::move(suffix));
#endif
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

namespace {
struct Group {
  camada::SMTExprRef expr;
  SmallVector<size_t, 1> indices;
};

std::vector<camada::SMTExprRef> expressions(ArrayRef<Group> groups) {
  std::vector<camada::SMTExprRef> result;
  result.reserve(groups.size());
  for (const auto &g : groups)
    result.push_back(g.expr);
  return result;
}

// One decision owns the verdict and the obligations proved only under the
// retractable chain order. Assumptions leave the walk solver intact. An
// asserted disjunction instead consumes the solver until the next renewal.
struct DecisionDriver {
  encode::Terms &t;
  const checks::Checks &checks;
  bool all;
  bool incrementalBMC;
  function_ref<void(const checks::Check &, Model &)> violated;
  function_ref<size_t(size_t, Model &)> selectViolation;
  bool parallelWitness;
  bool *solverUsed; // Non-null for asserted queries only.

  Verdict v{};
  std::vector<size_t> chainHolds{};
  bool redo = false;
  bool deferredPass = false;
  unsigned phase = 0;

  bool asserted() const { return solverUsed != nullptr; }
  bool unwinding() const { return phase != 0; }
  bool inPhase(const checks::Check &c) const {
    return (c.isUnwinding() ? (c.boundCut ? 2u : 1u) : 0u) == phase;
  }

  void hold(ArrayRef<size_t> indices, bool chained) {
    for (size_t idx : indices) {
      v.status[idx] = Status::Holds;
      if (chained)
        chainHolds.push_back(idx);
    }
  }

  // A conditional proof cannot count towards a final verdict.
  bool clearChainHolds() {
    bool cleared = false;
    for (size_t idx : chainHolds)
      if (v.status[idx] == Status::Holds) {
        v.status[idx] = Status::NotChecked;
        cleared = true;
      }
    chainHolds.clear();
    return cleared;
  }

  // A chain failure is conclusive only when no earlier proof depends
  // on the chain. Otherwise decide in exact order directly. Probing the
  // held checks first would destroy the current model and require another
  // exact solve both when they hold and when one fails.
  bool mustRedo(size_t idx) {
    if (checks[idx].boundCut)
      return false;
    redo = clearChainHolds();
    return redo;
  }

  void markFailure(size_t idx) {
    v.status[idx] = Status::Fails;
    v.kind = Verdict::Violated;
    v.check = &checks[idx];
    // As in sequential solving, omit constant-false checks after idx
    // in this phase. Earlier unchecked groups retain their status.
    for (size_t j = idx + 1; j < checks.size(); ++j)
      if (inPhase(checks[j]))
        v.status[j] = Status::NotChecked;
  }

  void reportFirst(size_t idx) {
    Model model(t.solver(), t);
    model.assumeTrue(checks[idx].violated);
    if (selectViolation && !unwinding())
      idx = selectViolation(idx, model);
    markFailure(idx);
    violated(checks[idx], model);
  }

  // Stop this pass. A redo must rebuild the model before any callback.
  bool firstFailure(size_t idx, bool notify = true) {
    if (!mustRedo(idx)) {
      if (notify)
        reportFirst(idx);
      else
        markFailure(idx);
    }
    return true;
  }

  void reportAll(ArrayRef<size_t> failed, bool notify = true) {
    Model model(t.solver(), t);
    for (size_t idx : failed) {
      v.status[idx] = Status::Fails;
      if (!v.check) {
        v.kind = Verdict::Violated;
        v.check = &checks[idx];
      }
      if (notify)
        violated(checks[idx], model);
    }
  }

  // An unknown answer leaves any earlier violation in place.
  bool unknown(size_t idx, std::string detail) {
    if (!v.check) {
      v.kind = Verdict::Unknown;
      v.check = &checks[idx];
      v.detail = std::move(detail);
    }
    return true;
  }

  void append(std::vector<Group> &groups, DenseMap<const void *, size_t> &byId, size_t idx) {
    const auto &term = checks[idx].violated;
    auto [it, fresh] = byId.try_emplace(term.id(), groups.size());
    if (fresh)
      groups.push_back({t.solverTerm(term), {idx}});
    else
      groups[it->second].indices.push_back(idx);
  }

  bool sameProperty(ArrayRef<Group> groups) const {
    return llvm::all_of(groups, [&](const Group &g) {
      return checks[g.indices.front()].property == checks[groups[0].indices.front()].property;
    });
  }

  bool solveAssuming(std::vector<Group> &groups);
  bool solveAsserted(std::vector<size_t> &pending);

  bool runPhase() {
    std::vector<size_t> pending;
    std::vector<Group> groups;
    DenseMap<const void *, size_t> byId;
    for (size_t i = 0; i < checks.size(); ++i) {
      const auto &check = checks[i];
      if (check.baseCandidate != SIZE_MAX || !inPhase(check) ||
          v.status[i] != Status::NotChecked)
        continue;
      if (t.isFalse(check.violated)) {
        v.status[i] = Status::Holds;
        continue;
      }
      // A constant unwinding failure needs no query. The asserted path
      // skips its model callback, as requested by skipUnwindModel.
      if (unwinding() && incrementalBMC && t.isTrue(check.violated)) {
        if (!all)
          return firstFailure(i, !asserted());
        reportAll({i}, !asserted());
        continue;
      }
      // Asserted queries must materialize expressions after each renewal.
      if (asserted())
        pending.push_back(i);
      else
        append(groups, byId, i);
    }
    return asserted() ? solveAsserted(pending) : solveAssuming(groups);
  }

  void runPass() {
    // Assertions before unsupported coverage, then bound cuts. A larger
    // bound cannot discharge unsupported coverage.
    for (phase = 0; phase < 3; ++phase) {
      if (runPhase()) {
        if (!redo)
          v.deferred = clearChainHolds();
        return;
      }
    }
  }

  Verdict run() {
    v.status.assign(checks.size(), Status::NotChecked);
    // An open bound cut advances incremental BMC without claiming safety.
    // Otherwise finish the deferred proofs in exact order, or restart all
    // phases if the earlier checks could change the first failure.
    deferredPass = incrementalBMC && !all && t.hasDeferredFreeOrder();
    runPass();
    if (redo) {
      v.status.assign(checks.size(), Status::NotChecked);
      v.kind = Verdict::Safe;
      v.check = nullptr;
      redo = false;
    } else if (!deferredPass || chainHolds.empty() || !t.hasDeferredFreeOrder()) {
      return std::move(v);
    }
    clearChainHolds();
    t.releaseChainOrder();
    deferredPass = false;
    runPass();
    return std::move(v);
  }
};

bool DecisionDriver::solveAssuming(std::vector<Group> &groups) {
  auto &s = t.solver();
  JointQuery joint;
  // Retaining an ordinary proof can slow down sibling claims in this
  // phase. Count distinct program claims before solveGroups moves groups
  // or reduces them to a smaller set for rechecking.
  const size_t incrementalClaims = incrementalBMC && !unwinding() ? groups.size() : 0;
  auto checkIndividually = [&](ArrayRef<Group> rem) -> bool {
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
      case camada::CheckResult::SAT:
        if (!all)
          return firstFailure(g.indices.front());
        reportAll(g.indices);
        break;
      case camada::CheckResult::UNSAT:
        hold(g.indices, t.hasDeferredFreeOrder());
        break;
      case camada::CheckResult::UNKNOWN:
        if (v.check)
          return true;
        return unknown(g.indices.front(), "solver answered unknown: " + s.reasonUnknownDetail());
      }
    }
    return false;
  };

  // Always keep the same individual assumptions and order as sequential
  // BMC. A joint OR alone can block even the first counterexample by
  // bit-blasting unrelated cones (#1415). Search it in a snapshot only
  // for opposite branches, and only while the primary solve is pending.
  auto solveGroups = [&](std::vector<Group> pendingGroups) -> bool {
    if (!all) {
      if (parallelWitness && incrementalBMC && !unwinding() && pendingGroups.size() > 1) {
        SmallVector<encode::Term, 16> guards;
        for (const Group &g : pendingGroups)
          guards.push_back(checks[g.indices.front()].violated);
        if (t.oppositeBranches(guards) && joint.start()) {
          try {
            // The parent may pass a check that holds only under the chain
            // order while this search runs; a model in the exact order
            // reports a failure sequential exact solving could report.
            t.releaseChainOrder();
            if (s.checkSatAssuming({disjunction(s, expressions(pendingGroups))}) ==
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
      return checkIndividually(pendingGroups);
    }

    while (!pendingGroups.empty()) {
      if (pendingGroups.size() == 1)
        return checkIndividually(pendingGroups);
      auto query = disjunction(s, expressions(pendingGroups));
      switch (encode::checked(s, s.checkSatAssuming(t.withChainOrder({query})))) {
      case camada::CheckResult::UNSAT:
        for (const Group &g : pendingGroups)
          hold(g.indices, t.hasDeferredFreeOrder());
        return false;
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
          return checkIndividually(next);
        std::sort(failed.begin(), failed.end());
        reportAll(failed);
        pendingGroups = std::move(next);
        break;
      }
      case camada::CheckResult::UNKNOWN:
        return checkIndividually(pendingGroups);
      }
    }
    return false;
  };

  bool usedChain = t.hasDeferredFreeOrder();
  if (solveGroups(groups))
    return true;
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
      return solveGroups(std::move(recheck));
    }
  }
  return false;
}

bool DecisionDriver::solveAsserted(std::vector<size_t> &pending) {
  while (!pending.empty()) {
    // A later query must not see the disjunction an earlier one asserted.
    if (*solverUsed)
      t.renew();
    camada::SMTSolver &s = t.solver();
    std::vector<Group> groups;
    DenseMap<const void *, size_t> byId;
    for (size_t idx : pending)
      append(groups, byId, idx);
    auto violatedInModel = [&](const Group &g) {
      auto b = s.getBool(g.expr);
      return b && b.value();
    };
    // A satisfying model for a single group needs no evaluation.
    auto firstViolated = [&](ArrayRef<Group> gs) {
      return gs.size() == 1 ? gs.begin() : llvm::find_if(gs, violatedInModel);
    };
    bool usedChain = t.hasDeferredFreeOrder();
    // Try the earliest claim before bit-blasting the whole phase. On a
    // retained walk solver a temporary assumption keeps useful clauses.
    // For loop cuts the earliest is the one the search below would report,
    // in every mode, so probe it on a fresh solver too: the disjunction
    // bit-blasts the cones of later cuts (list traversals over the heap)
    // that this answer never needs.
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
    if (!all && groups.size() > 1 && (unwinding() || t.hasPreservedQueryState())) {
      camada::CheckResult probed = probeFirst();
      if (probed == camada::CheckResult::SAT) {
        *solverUsed = true;
        return firstFailure(groups.front().indices.front());
      }
      if (probed == camada::CheckResult::UNSAT && !usedChain) {
        *solverUsed = true;
        hold(groups.front().indices, false);
        llvm::erase_if(pending, [&](size_t idx) { return v.status[idx] == Status::Holds; });
        s.addConstraint(s.mkNot(groups.front().expr));
        groups.erase(groups.begin());
        if (groups.empty())
          break;
      }
    }
    if (usedChain)
      s.addConstraint(t.solverTerm(t.chainOrder()));
    s.addConstraint(disjunction(s, expressions(groups)));
    *solverUsed = true;

    switch (encode::checked(s, s.check())) {
    case camada::CheckResult::UNSAT:
      if (!deferredPass && usedChain && t.hasDeferredFreeOrder()) {
        t.releaseChainOrder();
        break;
      }
      hold(pending, usedChain);
      return false;
    case camada::CheckResult::SAT: {
      if (!all) {
        ArrayRef<Group> candidates(groups);
        const Group *first = firstViolated(candidates);
        if (first == candidates.end())
          return unknown(pending[0], "the solver's model violates no check");
        // A model that violates a program claim is the verdict when no
        // claim before it has another property: naming a lower one would
        // need a proof of the claims before it, which may never end
        // (#2662), and could only change the line reported. firstFailure
        // reports the earliest claim this model itself violates.
        if (!unwinding() && sameProperty(candidates.take_front(first - candidates.begin() + 1)))
          return firstFailure(first->indices.front());
        // Otherwise search for the lowest failing check: it decides the
        // property reported, and the lowest open cut the next bound. Groups are
        // in index order, so binary search over [lo, hi) for an earlier
        // failing group: each slice's disjunction implies the one asserted,
        // and popping after each step keeps the solver at push depth 1.
        size_t lo = 0, hi = first - candidates.begin();
        bool needModel = false;
        while (lo < hi) {
          size_t mid = lo + (hi - lo + 1) / 2;
          ArrayRef<Group> slice = candidates.slice(lo, mid - lo);
          // Model validation may refine deferred pairs in this scope.
          // Pop their assertion records with the temporary disjunction.
          auto mark = t.markConstraints();
          s.addConstraint(disjunction(s, expressions(slice)));
          camada::CheckResult earlierResult = encode::checked(s, s.check());
          if (earlierResult == camada::CheckResult::SAT) {
            const Group *earlier = firstViolated(slice);
            if (earlier == slice.end()) {
              t.rollbackConstraints(mark);
              return unknown(pending[0], "the solver's model violates no check");
            }
            first = earlier;
            hi = first - candidates.begin();
            if (lo == hi) {
              needModel = false;
              break;
            }
            t.rollbackConstraints(mark);
            needModel = true;
          } else {
            // Unsatisfiable: the disjunction already asserted covers slice,
            // so none of those groups can fail anywhere; unknown says nothing.
            if (earlierResult == camada::CheckResult::UNSAT) {
              for (const Group &g : slice)
                hold(g.indices, usedChain);
              t.rollbackConstraints(mark);
              lo = mid;
              needModel = true;
            } else {
              t.rollbackConstraints(mark);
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
        return firstFailure(first->indices.front());
      }
      std::vector<size_t> failed, next;
      for (const Group &g : groups) {
        std::vector<size_t> &to = groups.size() == 1 || violatedInModel(g) ? failed : next;
        to.insert(to.end(), g.indices.begin(), g.indices.end());
      }
      if (failed.empty())
        return unknown(pending[0], "the solver's model violates no check");
      std::sort(failed.begin(), failed.end());
      reportAll(failed);
      pending = std::move(next);
      break;
    }
    case camada::CheckResult::UNKNOWN:
      return unknown(pending[0], "solver answered unknown: " + s.reasonUnknownDetail());
    }
  }
  return false;
}
} // namespace

bool dischargeDeferred(encode::Terms &t, const checks::Checks &checks, Verdict &v) {
  if (!v.check || !v.check->boundCut || !t.hasDeferredFreeOrder())
    return false;

  // The chain already witnesses an open cut. For the checks before it,
  // dropping the chain assumption without emitting free-order separation
  // admits every exact layout (and possibly overlapping objects). Only
  // UNSAT proves anything here. Otherwise replay in the exact layout.
  SmallVector<size_t, 16> pending;
  SmallVector<camada::SMTExprRef, 16> claims;
  for (size_t i = 0; i < checks.size(); ++i) {
    const auto &c = checks[i];
    if (c.baseCandidate != SIZE_MAX || v.status[i] != Status::NotChecked ||
        (c.boundCut && &c > v.check))
      continue;
    pending.push_back(i);
    claims.push_back(t.solverTerm(c.violated));
  }
  auto &s = t.solver();
  if (!claims.empty() &&
      encode::checked(s, s.checkSatAssuming({disjunction(s, claims)})) !=
          camada::CheckResult::UNSAT)
    return false;
  for (size_t i : pending)
    v.status[i] = Status::Holds;
  v.deferred = false;
  return true;
}

Verdict decide(encode::Terms &t, const checks::Checks &checks, bool all, bool incrementalBMC,
               function_ref<void(const checks::Check &, Model &)> violated,
               function_ref<size_t(size_t, Model &)> selectViolation, bool parallelWitness) {
  return DecisionDriver{t, checks, all, incrementalBMC, violated, selectViolation,
                        parallelWitness, nullptr}.run();
}

Verdict decideNonIncremental(encode::Terms &t, const checks::Checks &checks, bool all,
                             bool skipUnwindModel,
                             function_ref<void(const checks::Check &, Model &)> violated,
                             bool &solverUsed,
                             function_ref<size_t(size_t, Model &)> selectViolation) {
  solverUsed = false;
  return DecisionDriver{t, checks, all, skipUnwindModel, violated, selectViolation,
                        false, &solverUsed}.run();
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

} // namespace vereda::solver
