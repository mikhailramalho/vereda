// Stage solver: camada glue. Owns the solver choice and decides the checks.
#pragma once
#include "checks/checks.h"
#include "solver/model.h"
#include <camada/camada.h>
#include <chrono>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/Support/Error.h>
#include <string>

namespace vereda::solver {

// Bitwuzla, Z3 or CVC5, subject to what camada was built with. With
// incremental set, Bitwuzla uses bv-cnf-scope=permanent for assumption reuse.
llvm::Expected<camada::SMTSolverRef> create(camada::SolverKind kind, bool incremental = false);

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
  bool timedOut = false;                // Unknown because decide's limit ran out
};

// Incremental mode: asks one solver about each check under its own assumption,
// assertions before unwinding assertions. Calls violated on each satisfiable
// one while its model is available, and stops there unless all is set.
// With skipUnwindModel, an unwinding check that folds to true fails without a solver call,
// as in decideNonIncremental. A nonzero limit bounds the time of the checks
// until one fails; past it the verdict is Unknown, with timedOut set.
// violated gets one Model per solver answer, shared by every check that answer violates.
Verdict decide(encode::Terms &t, const checks::Checks &checks, bool all, bool skipUnwindModel,
               llvm::function_ref<void(const checks::Check &, Model &)> violated,
               std::chrono::milliseconds limit = {});

// Non-incremental mode: asserts each phase's disjunction directly and calls
// check() without assumptions or push/pop. When a further query is needed
// (unwinding assertions after assertions held, or remaining checks under all),
// freshWalk supplies a fresh solver, terms and checks for the same walk (the
// same terms on a renewed solver, or those of a new walk).
// Sets solverUsed if at least one check() call was made on the initial solver.
// A nonzero limit bounds the time of the checks until one fails; past it the
// verdict is Unknown, with timedOut set.
// violated gets one Model per solver answer, shared by every check that answer violates.
Verdict decideNonIncremental(
    encode::Terms &t, const checks::Checks &checks, bool all, bool skipUnwindModel,
    llvm::function_ref<std::pair<encode::Terms *, const checks::Checks *>()> freshWalk,
    llvm::function_ref<void(encode::Terms &, const checks::Checks &, size_t, Model &)> violated,
    bool &solverUsed, std::chrono::milliseconds limit = {});

} // namespace vereda::solver
