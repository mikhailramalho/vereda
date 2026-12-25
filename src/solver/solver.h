// Stage solver: camada glue. Owns the solver choice and decides the checks.
#pragma once
#include "checks/checks.h"
#include "solver/model.h"
#include <camada/camada.h>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/Support/Error.h>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace vereda::solver {

// Reuse individual UNSAT answers within a single induction bound. No solver
// handles or model data escape a step, even when the steps use different solvers.
class ProofRound {
  ProofRound *previous;
  std::unordered_map<std::string, uint64_t> prefixes;
  std::unordered_map<uint64_t, std::unordered_set<std::string>> proved;
  uint64_t nextPrefix = 1;
  uint64_t gen = 1;
  size_t reused = 0;
public:
  explicit ProofRound(bool enabled);
  ~ProofRound();
  ProofRound(const ProofRound &) = delete;
  ProofRound &operator=(const ProofRound &) = delete;
  size_t hits() const { return reused; }
  uint64_t generation() const { return gen; }
  uint64_t internPrefix(const std::string &prefix);
  bool lookup(uint64_t prefixId, const std::string &suffix);
  void remember(uint64_t prefixId, std::string suffix);
  void discard();
};

// Whether this build provides the requested backend, without creating it.
bool available(camada::SolverKind kind);

// Bitwuzla, Z3 or CVC5, subject to what camada was built with. With
// incremental set, Bitwuzla uses bv-cnf-scope=permanent for assumption reuse.
// Inductive steps keep two-sided affine equalities during variable substitution.
llvm::Expected<camada::SMTSolverRef> create(camada::SolverKind kind, bool incremental = false,
                                           bool inductionStep = false);

// Makes a Bitwuzla abort (an internal error, a failed check of its own)
// throw vereda::Unsupported with encode::SolverAborted and Bitwuzla's
// message, which the run ends on as UNKNOWN, instead of camada's handler
// ending the process. The callback is per thread, and camada installs its
// own with every Bitwuzla context, so create() calls this after each.
void throwOnAbort();

enum class Status { NotChecked, Holds, Fails };

struct Verdict {
  enum Kind { Safe, Violated, Unknown } kind = Safe;
  const checks::Check *check = nullptr; // the first violated check, or the unknown one
  std::string detail;                   // reason, for Unknown
  std::vector<Status> status;           // per check, by index
  // Some checks were UNSAT only under the chain order (Terms::chainOrder)
  // and went back to NotChecked: an open cut may advance the bound, but no
  // claim of safety up to this bound may rest on the verdict.
  bool deferred = false;
};

// With the last asserted query removed, try to prove the outstanding
// obligations of a deferred bound cut without assuming an address order.
bool dischargeDeferred(encode::Terms &, const checks::Checks &, Verdict &);

// Incremental mode: asks one solver about individual or disjoined checks,
// assertions before unwinding assertions. Calls violated on each satisfiable
// one while its model is available, and stops there unless all is set.
// In incremental BMC, split eligible safety queries and skip the solver call
// for an unwinding check that already folds to true.
// violated gets one Model per solver answer, shared by every check that answer violates.
// With parallelWitness, the driver also accepts a violation callback in
// a forked process while the individual query is outstanding. Only the
// winner calls violated. The caller must be single-threaded in this mode.
Verdict decide(encode::Terms &t, const checks::Checks &checks, bool all, bool incrementalBMC,
               llvm::function_ref<void(const checks::Check &, Model &)> violated,
               llvm::function_ref<size_t(size_t, Model &)> selectViolation = {},
               bool parallelWitness = false);

// Checks every still-unchecked check in subset (indices into checks, SIZE_MAX
// ignored) individually with checkSatAssuming, skipping any already marked
// Holds or Fails in verdict.status. Each SAT model also sweeps the remaining
// entries of subset and marks every violated one Fails. An UNKNOWN answer
// leaves that check's status unchanged.
void refuteRemaining(encode::Terms &t, const checks::Checks &checks, Verdict &verdict,
                     llvm::ArrayRef<size_t> subset);

// Non-incremental mode: asserts each phase's disjunction directly and calls
// check() without assumptions or push/pop. When a further query is needed
// (unwinding assertions after assertions held, or remaining checks under all),
// it renews t's solver first.
// Sets solverUsed if at least one check() call was made.
// violated gets one Model per solver answer, shared by every check that answer violates.
Verdict decideNonIncremental(encode::Terms &t, const checks::Checks &checks, bool all,
                             bool skipUnwindModel,
                             llvm::function_ref<void(const checks::Check &, Model &)> violated,
                             bool &solverUsed,
                             llvm::function_ref<size_t(size_t, Model &)> selectViolation = {});

} // namespace vereda::solver
