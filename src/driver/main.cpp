// Stage driver: parses options, runs the stages, prints the verdict.
#include "analysis/termination.h"
#include "analysis/cycle_inputs.h"
#include "driver/parallel.h"
#include "analysis/candidates.h"
#include "analysis/octagons.h"
#include "analysis/affine.h"
#include "analysis/source_invariant.h"
#include "analysis/recurrences.h"
#include "analysis/reachability.h"
#include "analysis/state_closure.h"
#include "analysis/race.h"
#include "analysis/thread_invariant.h"
#include "analysis/thread_modular.h"
#include "checks/checks.h"
#include "encode/backward.h"
#include "encode/encoder.h"
#include "ir/load.h"
#include "ir/threads.h"
#include "solver/float_boxes.h"
#include "solver/solver.h"
#include "util/log.h"
#include "walker/ranking.h"
#include "walker/walker.h"
#include "witness/counterexample.h"
#include "witness/witness.h"
#include "vereda-version.h"

#include <llvm/ADT/ScopeExit.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/ADT/StringSwitch.h>
#include <llvm/Config/llvm-config.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/ErrorHandling.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/WithColor.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Support/xxhash.h>

#include <cstdio>
#include <cstdlib>
#include <new>
#include <cerrno>
#include <algorithm>
#include <charconv>
#include <cstring>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <sys/resource.h>
#include <sys/socket.h>
#include <unistd.h>

#ifdef VEREDA_MIMALLOC
#include <mimalloc.h>
#endif

using namespace llvm;
using vereda::util::progress;
using vereda::util::info;
using vereda::util::results;

static cl::OptionCategory veredaOptions("Vereda options");

static cl::opt<std::string> inputFile(cl::Positional, cl::desc("<file.bc|file.ll>"),
                                      cl::Required, cl::cat(veredaOptions));
static cl::opt<bool> noBanner("no-banner", cl::Hidden,
                             cl::desc("Banner already printed by the front end"), cl::cat(veredaOptions));
static cl::opt<bool> dumpIROnly("dump-ir-only", cl::desc("Print the IR after the pass list and exit"), cl::cat(veredaOptions));
static cl::opt<bool> dumpIRToo("dump-ir-too", cl::desc("Print the IR after the pass list, then verify"), cl::cat(veredaOptions));
static cl::opt<bool> dumpSMTOnly("dump-smt-only",
                                 cl::desc("Print the formula as SMT-LIB after the walk and exit; "
                                          "it is satisfiable exactly when some check fails"), cl::cat(veredaOptions));
static cl::opt<bool> dumpSMTToo("dump-smt-too",
                                cl::desc("Print the formula as SMT-LIB after the walk, then solve"), cl::cat(veredaOptions));
static cl::opt<std::string> dumpDir("dump-dir",
                                    cl::desc("Write the --dump-* output to files in this directory "
                                             "(ir.ll, formula.smt2) instead of printing it"), cl::cat(veredaOptions));
static cl::opt<std::string> entry("entry", cl::desc("Entry function"), cl::init("main"), cl::cat(veredaOptions));
static cl::alias functionAlias("function", cl::desc("Alias for --entry"), cl::aliasopt(entry), cl::cat(veredaOptions));
static cl::opt<unsigned> unwind("unwind",
                                cl::desc("Loop iterations and recursion depth (default: "
                                         "unroll until the next iteration is unreachable)"),
                                cl::init(0), cl::cat(veredaOptions));
static cl::opt<std::string> unwindSetName(
    "unwindsetname", cl::value_desc("name:idx:nr,..."),
    cl::desc("Unwind loop idx (from 0 in each function, as the unwinding assertions number "
             "them) of function name nr times instead of --unwind; name may be clang's USR "
             "(c:@F@name#)"), cl::cat(veredaOptions));
// --unwindsetname's bounds by function and loop number.
static std::map<std::pair<std::string, unsigned>, unsigned> loopBounds;
static cl::opt<bool> noUnwindingAssertions(
    "no-unwinding-assertions",
    cl::desc("Assume loops and recursion end within the bound instead of checking it "
             "(unsound: a violation past the bound is missed). Incremental BMC still uses "
             "the unwinding assertions to pick the bound, as ESBMC does"), cl::cat(veredaOptions));
static cl::opt<bool> noSummarizeArrayLoops(
    "no-summarize-array-loops",
    cl::desc("Unroll the counting loops that only write a[i], check or count, instead of "
             "replacing them by their effect"), cl::cat(veredaOptions));
static cl::opt<bool> noScalarReachability(
    "no-scalar-reachability",
    cl::desc("Do not try to exclude the error calls by the ranges of private scalar globals "
             "before the walk"), cl::cat(veredaOptions));
static cl::opt<bool> forceMallocSuccess("force-malloc-success",
                                        cl::desc("malloc never returns null"), cl::cat(veredaOptions));
static cl::opt<bool> ubPointerCheck(
    "ub-pointer-check",
    cl::desc("Check null dereferences and nonnull arguments, accesses to freed memory, "
             "writes into string literals and const objects, and frees "
             "(default on; =false disables)"),
    cl::init(true), cl::cat(veredaOptions));
static cl::opt<bool> ubPointerRelationCheck(
    "ub-pointer-relation-check",
    cl::desc("Check that <, <=, > and >= compare pointers into one object, under the pointer "
             "check (default on; =false disables)"),
    cl::init(true), cl::cat(veredaOptions));
static cl::opt<bool> noAssertions("no-assertions", cl::desc("Do not check user assertions"), cl::cat(veredaOptions));
static cl::opt<std::string> errorLabel("error-label", cl::value_desc("label"),
                                       cl::desc("Check that the C label <label> is never reached"), cl::cat(veredaOptions));
static cl::opt<bool> ubDivByZeroCheck(
    "ub-div-by-zero-check",
    cl::desc("Check integer division and remainder by zero (default on; =false disables)"),
    cl::init(true), cl::cat(veredaOptions));
static cl::opt<bool> ubCountZeroCheck(
    "ub-count-zero-check", cl::desc("Check undefined zero arguments to count-leading/trailing-zeros"), cl::cat(veredaOptions));
static cl::opt<bool> ubFloatCastOverflowCheck(
    "ub-float-cast-overflow-check",
    cl::desc("Check out-of-range floating-point to integer conversions"), cl::cat(veredaOptions));
static cl::opt<bool> userAddresses(
    "user-addresses",
    cl::desc("On a 64-bit target, assume every object lies in the lower half of the address "
             "space, as Linux user programs' do on x86-64 and AArch64; can hide failures at "
             "higher addresses"),
    cl::cat(veredaOptions));
static cl::opt<bool> ubAlignmentCheck(
    "ub-alignment-check", cl::desc("Check alignment of typed memory accesses"), cl::cat(veredaOptions));
static cl::opt<bool> ubUninitCheck(
    "ub-uninit-check", cl::desc("Check reads of uninitialised local values and memory"), cl::cat(veredaOptions));
static cl::opt<bool> ubSignedOverflowCheck(
    "ub-signed-overflow-check",
    cl::desc("Check the signed overflow traps compiled into the IR (default on; =false leaves "
             "them out; vereda compiles them in for C)"),
    cl::init(true), cl::cat(veredaOptions));
static cl::opt<bool> unsignedOverflowCheck(
    "unsigned-overflow-check",
    cl::desc("Check the unsigned overflow traps compiled into the IR (default on; =false leaves "
             "them out; vereda compiles them in for C)"),
    cl::init(true), cl::cat(veredaOptions));
static cl::opt<bool> ubShiftCheck(
    "ub-shift-check",
    cl::desc("Check the shift traps compiled into the IR (default on; =false leaves them out; "
             "vereda compiles them in for C)"),
    cl::init(true), cl::cat(veredaOptions));
static cl::opt<bool> overflowCheck(
    "overflow-check",
    cl::desc("Both overflow flags; of it and either one's own flag, the later decides"),
    cl::init(true), cl::cat(veredaOptions));
static cl::opt<bool> memoryLeakCheck(
    "memory-leak-check", cl::desc("Check for unfreed heap objects at program end"), cl::cat(veredaOptions));
static cl::opt<bool> noReachableMemoryLeak(
    "no-reachable-memory-leak",
    cl::desc("With --memory-leak-check, check only unreachable heap objects"), cl::cat(veredaOptions));
static cl::opt<bool> ubDataRaceCheck(
    "ub-data-race-check", cl::desc("Check for data races under sequential consistency"), cl::cat(veredaOptions));
static cl::opt<bool> deadlockCheck(
    "deadlock-check", cl::desc("Check for global deadlock under sequential consistency"), cl::cat(veredaOptions));
static cl::opt<bool> vlaSizeCheck(
    "vla-size-check",
    cl::desc("Check non-positive VLA bounds and stack allocations above PTRDIFF_MAX "
             "(default on; =false disables)"),
    cl::init(true), cl::cat(veredaOptions));
static cl::opt<bool> unlimitedScanfCheck(
    "unlimited-scanf-check",
    cl::desc("Check that a scanf string of no width fits its object (default on; =false disables)"),
    cl::init(true), cl::cat(veredaOptions));
static vereda::driver::Parallel workers;
static cl::opt<bool> kInductionParallel("k-induction-parallel",
    cl::desc("Run k-induction with concurrent base and inductive steps"), cl::cat(veredaOptions));
static cl::opt<bool> simplePath("simple-path",
    cl::desc("Restrict unreach-call k-induction to distinct audited loop states"), cl::cat(veredaOptions));
static cl::list<std::string> invariantMarkers("invariant-markers", cl::Hidden, cl::cat(veredaOptions));
static cl::opt<bool> kInduction("k-induction", cl::desc("Prove safety by k-induction"), cl::cat(veredaOptions));
static cl::opt<bool> incrementalBMC(
    "incremental-bmc",
    cl::desc("Check bounds 1, 2, ... until the verdict does not depend on the bound (the "
             "default without --unwind)"), cl::cat(veredaOptions));
static cl::opt<bool> noIncrementalBMC(
    "no-incremental-bmc",
    cl::desc("Check one bound: unroll until the next iteration is unreachable, or to --unwind"), cl::cat(veredaOptions));
static cl::opt<unsigned> maxKStep("max-k-step",
                                  cl::desc("Largest bound for incremental BMC (default 384)"),
                                  cl::init(384), cl::cat(veredaOptions));
static cl::opt<bool> unlimitedKSteps("unlimited-k-steps",
                                     cl::desc("No largest bound for incremental BMC: raise it "
                                              "until a verdict or the time limit; "
                                              "--dump-smt-only still stops at --max-k-step"), cl::cat(veredaOptions));
static cl::opt<unsigned> maxInductiveStep(
    "max-inductive-step",
    cl::desc("Under --k-induction, cap the inductive step depth at this; "
             "retry when loops finish or candidates change (default: every bound)"),
    cl::init(std::numeric_limits<unsigned>::max()), cl::cat(veredaOptions));
static cl::opt<unsigned> kStep("k-step", cl::desc("Raise the bound of incremental BMC by this"),
                               cl::init(1), cl::cat(veredaOptions));
static cl::opt<bool> multiProperty("multi-property",
                                   cl::desc("Check every property instead of stopping at the "
                                            "first violation"), cl::cat(veredaOptions));
static cl::opt<bool> incrementalSolver(
    "incremental-solver",
    cl::desc("Keep one incremental solver across checks and bounds (with "
             "bv-cnf-scope=permanent on Bitwuzla) instead of a fresh one per solving phase"), cl::cat(veredaOptions));
static cl::opt<bool> freshSolver(
    "fresh-solver",
    cl::desc("Force a fresh Bitwuzla instance before solving, including resumed "
             "incremental-BMC bounds"), cl::cat(veredaOptions));
static cl::opt<bool> showLibraryStates(
    "show-library-states", cl::desc("Show Rust standard-library states in counterexamples"), cl::cat(veredaOptions));
static cl::opt<bool> fp2bv("fp2bv",
                           cl::desc("Encode floating point in bit-vectors, as camada does, instead "
                                    "of the solver's floating-point theory"), cl::cat(veredaOptions));
static cl::opt<std::string> witnessFile(
    "witness", cl::desc("Write an SV-COMP violation witness for reach_error (YAML 2.0), "
                        "cleanup (2.3) or data race (2.4), and under "
                        "any SV-COMP --property a TRUE answer as a correctness witness; - is "
                        "standard output"),
    cl::value_desc("file"), cl::cat(veredaOptions));
static cl::list<std::string> sanitized(
    "sanitized", cl::Hidden, cl::CommaSeparated,
    cl::desc("The clang sanitizer checks vereda compiled in, as -fsanitize= names them, "
             "for the [INFO] Checks line, which also lists those whose traps the IR holds"), cl::cat(veredaOptions));

using vereda::walker::Property;
static cl::opt<Property> property(
    "property", cl::desc("Count only the failures of one Vereda property, and print its verdict"),
    cl::values(clEnumValN(Property::All, "all", "every check (default)"),
               clEnumValN(Property::UnreachCall, "unreach-call",
                          "a call to reach_error, whose body is not walked"),
               clEnumValN(Property::NoDataRace, "no-data-race", "conflicting concurrent accesses"),
               clEnumValN(Property::NoOverflow, "no-overflow", "a clang sanitizer check"),
               clEnumValN(Property::ValidFree, "valid-free",
                          "a free of a pointer no allocator returned, or already freed"),
               clEnumValN(Property::ValidMemSafety, "valid-memsafety",
                          "an invalid free, an invalid dereference, or a heap object no "
                          "pointer in memory points to at main's return, exit or _Exit"),
               clEnumValN(Property::ValidMemCleanup, "valid-memcleanup",
                          "a heap object not freed where the program ends: at main's "
                          "return, exit, _Exit, abort or a failed assert"),
               clEnumValN(Property::Termination, "termination",
                          "every run ends: TRUE when loops and recursion are proved finite, "
                          "or when the bound unwinds every loop; never FALSE")),
    cl::init(Property::All), cl::cat(veredaOptions));
static cl::opt<camada::SolverKind> solverKind(
    "solver", cl::desc("SMT solver"),
    cl::values(clEnumValN(camada::SolverKind::Bitwuzla, "bitwuzla", "Bitwuzla (default)"),
               clEnumValN(camada::SolverKind::Z3, "z3", "Z3"),
               clEnumValN(camada::SolverKind::CVC5, "cvc5", "cvc5")),
    cl::init(camada::SolverKind::Bitwuzla), cl::cat(veredaOptions));

static void printVersion(raw_ostream &os) {
  os << "Vereda " VEREDA_VERSION " (LLVM " LLVM_VERSION_STRING ", camada " VEREDA_CAMADA_VERSION
        ", commit " VEREDA_COMMIT ")\n";
  os.flush();
}

// Prints a dump, or writes it to name in --dump-dir. Returns false on a
// write error, already reported.
static bool dump(StringRef name, function_ref<void(raw_ostream &)> write) {
  if (dumpDir.empty()) {
    write(outs());
    return true;
  }
  SmallString<128> path(dumpDir);
  sys::path::append(path, name);
  std::error_code ec = sys::fs::create_directories(dumpDir);
  if (!ec) {
    raw_fd_ostream os(path, ec);
    if (!ec)
      write(os);
  }
  if (ec) {
    errs() << "vereda: cannot write " << path << ": " << ec.message() << "\n";
    return false;
  }
  info() << "Wrote " << path << "\n";
  return true;
}

// Under --property, the SV-COMP verdict on a line of its own, as ESBMC's
// wrapper prints it.
static void svcomp(StringRef verdict) {
  if (property != Property::All)
    outs() << verdict << "\n";
}

// Exit code of a run that ends in an error rather than a verdict: a bad
// option, an input that cannot be loaded, a solver that cannot be created,
// a dump that cannot be written or no memory left. ESBMC uses 6 too, so 1
// means VERIFICATION FAILED only.
static const int ErrorExit = 6;

[[noreturn]] static void outOfMemory() {
  outs().flush();
  // The new-handler may run with no memory left for std::string or stdio's
  // buffers, so the report, with the process's own peak, is formatted on the
  // stack and written to stderr, leaving stdout dumps untouched.
  char report[96] = "vereda: out of memory\n";
  char *end = report + std::strlen(report);
  rusage usage;
  if (getrusage(RUSAGE_SELF, &usage) == 0) {
    end = std::copy_n("[INFO] Peak memory: ", 20, end);
    end = std::to_chars(end, std::end(report) - 4, usage.ru_maxrss / 1024).ptr; // KB on Linux
    end = std::copy_n(" MB\n", 4, end);
  }
  (void)!::write(STDERR_FILENO, report, end - report);
  std::_Exit(ErrorExit);
}

static int unknown(const Twine &reason) {
  workers.claim(false);
  results();
  outs() << "\nVERIFICATION UNKNOWN: " << reason << "\n";
  svcomp("UNKNOWN");
  return 2;
}

// What the witnesses need from the module, kept from before it is freed;
// set under --witness.
static std::optional<vereda::witness::WitnessModuleInfo> witnessInfo;

// The SV-COMP property --property names, if it is one.
static std::optional<vereda::witness::Specification> specification() {
  using vereda::witness::Specification;
  switch (property) {
  case Property::UnreachCall: return Specification::UnreachCall;
  case Property::NoDataRace: return Specification::NoDataRace;
  case Property::NoOverflow: return Specification::NoOverflow;
  case Property::Termination: return Specification::Termination;
  case Property::ValidMemSafety: return Specification::ValidMemSafety;
  case Property::ValidMemCleanup: return Specification::ValidMemCleanup;
  default: return std::nullopt;
  }
}

// Under the default property we can emit either kind of violation.
static bool violationWitnesses() {
  return property == Property::All || property == Property::UnreachCall ||
         property == Property::NoDataRace || property == Property::ValidMemCleanup;
}

// Set by a walk that left a check it could not make exactly
// (walker::Options::incomplete): no violation then is UNKNOWN.
static std::string incomplete;
// Resource exhaustion in a step must not suppress later base counterexamples.
static std::string inductionStorageStop;
// The loops the base case finished at every invocation, with its bound.
// A step runs them again instead of replacing them by a transition.
static std::map<const BasicBlock *, unsigned> finishedBounds;
// The termination prover met a call that may call back into the program:
// a walk that reaches one answers UNKNOWN.
static bool refuseCallbacks = false;

// TRUE under an SV-COMP property gets a correctness witness. Without
// unwinding assertions the answer holds only up to the bound, so it gets none.
// The exit code: 0, or 2 after an incomplete walk.
static int successful(llvm::ArrayRef<vereda::witness::LoopInvariant> invariants = {}) {
  if (!incomplete.empty()) {
    outs() << "\nVERIFICATION UNKNOWN: incomplete: " << incomplete << "\n";
    svcomp("UNKNOWN");
    return 2;
  }
  if (witnessInfo && specification() && !noUnwindingAssertions) {
    outs().flush(); // the file may be standard output too
    std::error_code ec;
    raw_fd_ostream os(witnessFile, ec);
    if (ec)
      errs() << "vereda: cannot write " << witnessFile << ": " << ec.message() << "\n";
    else if (Error err = vereda::witness::correctnessWitness(*witnessInfo, entry, os,
                                                             invariants, *specification()))
      errs() << "vereda: no witness: " << toString(std::move(err)) << "\n";
  }
  WithColor(outs(), raw_ostream::GREEN, /*Bold=*/true) << "VERIFICATION SUCCESSFUL";
  outs() << "\n";
  svcomp("TRUE");
  return 0;
}

// Started before main, so the total covers the whole run.
static const vereda::util::Stopwatch runTime;

// Ends the run with code once its output is written, without freeing the
// solver, the terms or the module: that took about 2 s after a large walk,
// for memory the process is about to give back
// (docs/survey/2026-11-24-exit-without-teardown.md). The files this driver
// writes are closed by then. A build with AddressSanitizer tears down as
// usual, so that its leak check still runs, and so does a run whose standard
// output failed, for outs()'s destructor to report it.
static int finish(int code) {
  workers.claim(code == 0 || code == 1);
  // Also cover runs that stop before walking. ASan returns through main after
  // an inner finish(), so emit the totals only once. Keep stdout-only dumps
  // parseable as LLVM IR or SMT-LIB.
  static bool reported = false;
  if (!reported && !((dumpIROnly || dumpSMTOnly) && dumpDir.empty())) {
    info() << "Total time: " << runTime.elapsed() << "\n";
    if (workers.base())
      info() << "Base-only peak memory: " << vereda::util::peakMemory() << "\n";
    else {
      rusage usage{};
      getrusage(RUSAGE_SELF, &usage);
      info() << "Peak memory: " << (usage.ru_maxrss + workers.peak) / 1024 << " MB\n";
    }
    reported = true;
  }
  outs().flush();
  errs().flush();
  if (!LLVM_ADDRESS_SANITIZER_BUILD && !outs().has_error()) {
    std::fflush(nullptr); // anything a solver printed through stdio
    std::_Exit(code);
  }
  return code;
}

// What bmc() returns under --incremental-bmc when a loop or recursion needs
// a larger bound.
static const int BoundTooSmall = -1;
// The largest bound whose BoundTooSmall rested on checks found UNSAT only
// under the chain order (solver::Verdict::deferred), or 0. Such a bound is
// not a base case: before the run ends without a failure, an exact base
// (exactBase) must cover it.
static unsigned deferredBound = 0;
static bool exactBase = false;

// Whether the sanitizer traps of a kind are checked: own, or both when
// that came later; true unless the deciding flag is =false.
static bool trapsChecked(const cl::opt<bool> &own, const cl::opt<bool> *both = nullptr) {
  if (both && both->getNumOccurrences() &&
      (!own.getNumOccurrences() || both->getPosition() > own.getPosition()))
    return *both;
  return own;
}

// The checks this run counts, each named after the flag that controls it,
// for an [INFO] line that gives the verdict its scope. A property counts
// only its own checks and the unwinding assertions (walker::counts). The
// sanitizers are those vereda compiled in (--sanitized) and those whose
// traps the IR holds.
static std::string checkFamilies(const Module &m) {
  bool all = property == Property::All;
  SmallVector<StringRef, 12> on;
  if (property == Property::NoDataRace || (all && ubDataRaceCheck))
    on.push_back("data race");
  if (deadlockCheck)
    on.push_back("deadlock");
  if (all && !noAssertions)
    on.push_back("assertions");
  if (property == Property::UnreachCall)
    on.push_back("reach-error");
  // As the walker counts an error label: as an assertion, or the error
  // location under unreach-call.
  std::string label = "error-label " + errorLabel;
  if (!errorLabel.empty() && ((all && !noAssertions) || property == Property::UnreachCall))
    on.push_back(label);
  if (!noUnwindingAssertions)
    on.push_back("unwinding-assertions");
  if (all && ubPointerCheck)
    on.push_back("pointer");
  if (all && ubPointerCheck && ubPointerRelationCheck)
    on.push_back("pointer-relation");
  if (property == Property::ValidFree)
    on.push_back("valid-free");
  if (property == Property::ValidMemSafety)
    on.push_back("valid-memsafety");
  if (property == Property::ValidMemCleanup)
    on.push_back("valid-memcleanup");
  if (all && memoryLeakCheck)
    on.push_back(noReachableMemoryLeak ? "memory-leak (unreachable)" : "memory-leak");
  if (all && ubDivByZeroCheck)
    on.push_back("div-by-zero");
  if (all && vlaSizeCheck)
    on.push_back("vla-size");
  std::set<std::string> sanitizers(sanitized.begin(), sanitized.end());
  if (const NamedMDNode *md = m.getNamedMetadata("vereda.sanitized"))
    for (const MDNode *n : md->operands())
      sanitizers.insert(cast<MDString>(n->getOperand(0))->getString().str());
  if (all || property == Property::NoOverflow)
    for (const std::string &s : sanitizers) {
      StringRef name = StringSwitch<StringRef>(s)
                           .Case("signed-integer-overflow", "signed-overflow")
                           .Case("unsigned-integer-overflow", "unsigned-overflow")
                           .Case("integer-divide-by-zero", "div-by-zero")
                           .Case("vla-bound", "vla-size")
                           .Default(s);
      if (!is_contained(on, name))
        on.push_back(name);
    }
  if (all && ubFloatCastOverflowCheck)
    on.push_back("float-cast-overflow");
  if (all && ubCountZeroCheck)
    on.push_back("count-zero");
  if (all && ubAlignmentCheck)
    on.push_back("alignment");
  if (all && ubUninitCheck)
    on.push_back("uninit");
  return on.empty() ? "none" : join(on, ", ");
}

struct BMCState {
  vereda::walker::CleanupInputs cleanupInputs;
  bool allSchedules = false;
  std::string partialSchedule;
  bool boundedReduction = false;
  vereda::walker::Candidates baseCandidates;
  vereda::walker::CandidateTransition transition;
  std::set<const BasicBlock *> finishedLoops;
  vereda::analysis::WitnessRanges witnessRanges;
  bool boxedBaseProof = false;
  std::map<const BasicBlock *, vereda::encode::Term> reachedHeaders;
  camada::SMTSolverRef solver;
  vereda::encode::Terms terms;
  vereda::checks::Checks checks;
  vereda::walker::Trace trace;
  std::unique_ptr<vereda::memory::Memory> memory;
  std::unique_ptr<vereda::encode::Encoder> encoder;
  std::unique_ptr<vereda::walker::Incremental> walk;
  std::vector<std::pair<size_t, const BasicBlock *>> innerCuts;
  using EntryBound = vereda::walker::Candidates::EntryBound;
  std::map<size_t, EntryBound> entryChecks;
  std::vector<std::pair<const GlobalVariable *, vereda::encode::Term>> entryProbes;
  bool partialInner = false;
  bool arbitraryHeader = false;
  std::vector<vereda::encode::Term> checkedLassoCandidates;
  bool checkedLassoIncomplete = false;
  bool checkedLassoRequested = false;

  BMCState(camada::SMTSolverRef solver, Function &fn, bool trackInit = false)
      : solver(std::move(solver)), terms(*this->solver),
        memory(std::make_unique<vereda::memory::Memory>(terms, fn.getParent()->getDataLayout(),
                                                        trackInit)),
        encoder(std::make_unique<vereda::encode::Encoder>(terms, *memory, fp2bv)) {
    terms.delayLayout();
    memory->deferFreeOrder = true;
  }

  void observeOutputs() {
    for (const auto &check : checks)
      terms.observeLayout(check.violated);
    trace.observeLayout(terms);
    if (!terms.delayingLayout())
      return;
    for (const auto &arrival : reachedHeaders)
      terms.observeLayout(arrival.second);
    for (auto term : checkedLassoCandidates)
      terms.observeLayout(term);
  }

  bool reachedHeader(const BasicBlock *header) {
    auto arrival = reachedHeaders.find(header);
    if (arrival == reachedHeaders.end())
      return false;
    auto guard = terms.solverTerm(arrival->second);
    // Before the scope: asking may release the chain order, whose
    // constraints must outlive the pop.
    bool usedChain = terms.hasDeferredFreeOrder();
    solver->push();
    terms.constrainDivisions();
    auto reached = vereda::encode::checked(
        *solver, solver->checkSatAssuming(terms.withChainOrder({guard})));
    solver->pop();
    if (reached == camada::CheckResult::UNSAT && usedChain && terms.hasDeferredFreeOrder()) {
      terms.releaseChainOrder();
      solver->push();
      terms.constrainDivisions();
      reached = vereda::encode::checked(*solver, solver->checkSatAssuming({guard}));
      solver->pop();
    }
    return reached == camada::CheckResult::SAT;
  }

  bool resumable() const { return walk && walk->resumable(); }

  // An inductive step this state found inconclusive in a single round, with
  // nothing refined: its walk's sizes and hypotheses, and once the same sizes
  // came back, a hash of its formula. A later bound whose walk builds the
  // same formula under the same hypotheses gets the same answer.
  struct StepQuery {
    std::array<size_t, 4> sizes;
    bool propertyFirst;
    std::vector<vereda::analysis::Candidate> candidates;
    std::optional<uint64_t> formula;
    bool sameWalk(const StepQuery &other) const {
      return sizes == other.sizes && propertyFirst == other.propertyFirst &&
             candidates == other.candidates;
    }
  };
  std::optional<StepQuery> inconclusiveStep;

  // The assertions, the pending layout separations and every check's
  // claim, as the solver sees them. Nothing is asserted: flushing the
  // separations would make the later solve eager.
  uint64_t formulaHash() {
    std::string text, part;
    solver->dump(text);
    auto add = [&](vereda::encode::Term term) {
      part.clear();
      terms.solverTerm(term)->dump(part);
      text += part;
    };
    for (const auto &separation : terms.separations())
      add(terms.separationConstraint(separation));
    for (const auto &check : checks) {
      text += check.comment + check.loc.str();
      add(check.violated);
    }
    return llvm::xxh3_64bits(text);
  }
};

static vereda::analysis::WitnessDeclarations loadDeclarations() {
  // Only a mapped global needs Clang's declaration evidence. The front end
  // closes its end after publishing the complete file or giving up.
  if (const char *request = std::getenv("VEREDA_WITNESS_FD")) {
    int fd;
    if (StringRef(request).getAsInteger(10, fd) || fd < 3)
      return {};
    while (send(fd, "D", 1, MSG_NOSIGNAL) < 0 && errno == EINTR) {}
    char ack;
    while (recv(fd, &ack, 1, 0) < 0 && errno == EINTR) {}
  }
  if (const char *path = std::getenv("VEREDA_WITNESS_DECLS"))
    if (auto buffer = MemoryBuffer::getFile(path))
      return vereda::analysis::WitnessDeclarations((*buffer)->getBuffer());
  return {};
}

static const vereda::analysis::WitnessDeclarations &witnessDeclarations() {
  static const auto evidence = loadDeclarations();
  return evidence;
}

// A satisfiable arrival in an independent prefix establishes reachability
// without solving the suffix after a header. Failure gives no evidence.
static std::unique_ptr<BMCState> witnessPrefix(Function &fn) {
  try {
    auto created = vereda::solver::create(solverKind, true);
    if (!created) {
      consumeError(created.takeError());
      return {};
    }
    auto state = std::make_unique<BMCState>(std::move(*created), fn);
    vereda::walker::Options options;
    options.unwind = 1;
    options.property = Property::UnreachCall;
    options.forceMallocSuccess = forceMallocSuccess;
    options.userAddresses = userAddresses;
    options.showIterations = false;
    options.pragmaBounds = false;
    options.summarise = false;
    options.reachedHeaders = &state->reachedHeaders;
    if (Error e = vereda::walker::walk(fn, options, *state->encoder, *state->memory,
                                       state->checks, state->trace)) {
      consumeError(std::move(e));
      return {};
    }
    state->observeOutputs();
    return state;
  } catch (const vereda::Unsupported &) {
    return {};
  }
}

static std::vector<vereda::witness::LoopInvariant>
scalarInvariants(Function &fn, ArrayRef<vereda::analysis::ScalarFact> facts,
                 const vereda::ir::WitnessBits &bits) {
  if (facts.empty())
    return {};
  vereda::analysis::WitnessDeclarations declarations(witnessDeclarations);
  vereda::analysis::SourceInvariantCache cache;
  std::vector<std::pair<const BasicBlock *, vereda::witness::LoopInvariant>> mapped;
  for (const auto &[header, global, value] : facts) {
    vereda::analysis::Candidate candidate{
        header, {{global, APInt(value->getBitWidth(), 1)}}, {ConstantRange(value->getValue())}};
    if (auto source = vereda::analysis::sourceInvariant(candidate, declarations, &bits, &cache))
      mapped.push_back({header, {source->first, source->second}});
  }
  // The fixed point covers every visit but may include infeasible paths.
  // The proof is complete, so read arrivals off the IR and ask no solver.
  // A header without evidence loses its annotation, never the verdict.
  auto reached = vereda::analysis::certainBlocks(fn);
  std::vector<vereda::witness::LoopInvariant> result;
  for (auto &[header, invariant] : mapped)
    if (reached.contains(header))
      result.push_back(std::move(invariant));
  return result;
}

enum class LassoResult { Open, Finished, Proven };

// This reachable walk shares neither terms nor hypotheses with the original
// proof. Only a satisfiable NonTermination claim can change its answer.
static LassoResult checkedLasso(Function &fn, unsigned bound,
                                 std::unique_ptr<BMCState> &state,
                                 ArrayRef<uint64_t> inputs = {}) {
  if (!state || !state->resumable()) {
    auto created = vereda::solver::create(solverKind, true);
    if (!created) {
      consumeError(created.takeError());
      return LassoResult::Finished;
    }
    state = std::make_unique<BMCState>(std::move(*created), fn);
    vereda::walker::Options options;
    options.cycleInputs = inputs;
    options.property = Property::Termination;
    options.showIterations = false;
    options.summarise = false;
    options.assertions = false;
    options.multiProperty = multiProperty;
    options.pragmaBounds = false;
    options.loopBounds = loopBounds;
    state->walk = std::make_unique<vereda::walker::Incremental>(
        fn, options, *state->encoder, *state->memory, state->checks, state->trace);
  }
  if (Error e = state->walk->advance(bound)) {
    info() << "Checked lasso unavailable: " << toString(std::move(e)) << "\n";
    return LassoResult::Finished;
  }
  state->observeOutputs();
  vereda::checks::number(state->checks);
  vereda::checks::Checks claims;
  std::vector<size_t> indices;
  bool open = false;
  for (size_t i = 0; i < state->checks.size(); ++i) {
    const auto &c = state->checks[i];
    open |= c.isUnwinding() && !state->terms.isFalse(c.violated);
    if (c.property == vereda::checks::Property::NonTermination &&
        !state->terms.isFalse(c.violated)) {
      claims.push_back(c);
      indices.push_back(i);
    }
  }
  if (!claims.empty()) {
    bool proven = false;
    auto verdict = vereda::solver::decide(state->terms, claims, false, false,
        [&](const auto &claim, auto &model) {
          proven = true;
          model.assumeTrue(claim.violated);
          vereda::witness::printCounterexample(model, state->trace, state->checks,
              indices[&claim - claims.data()], outs(), showLibraryStates);
        });
    if (proven)
      return LassoResult::Proven;
    if (verdict.kind == vereda::solver::Verdict::Unknown)
      return LassoResult::Finished;
    state->terms.renew();
  }
  return open ? LassoResult::Open : LassoResult::Finished;
}

// Screen new claims on the transition we just solved. At depth one the
// checked back edge precedes the second hypothesis. The original path
// already includes the old hypotheses and safety of the assumed iteration.
// Conjoin every extra hypothesis on its guarded input before looking for
// a counterexample to any output. Dropping claims only weakens this premise.
// No UNSAT answer here discharges an obligation of the expanded proof.
static void refuteOnTransition(BMCState &state, std::vector<vereda::analysis::Candidate> &extra,
                               ModuleSlotTracker &slots) {
  auto &t = state.terms;
  auto &step = state.transition;
  if (step.goals.empty() || t.hasAbstractDivisions() || t.hasAbstractFloatingPoint())
    return;
  auto premise = t.boolean(true);
  for (const auto &c : extra) {
    auto it = step.hypotheses.find(c.header);
    if (it == step.hypotheses.end())
      continue;
    for (const auto &input : it->second) {
      auto bad = vereda::walker::candidateViolationAt(c, input, t);
      if (!bad)
        return;
      premise = t.land(premise, t.lnot(*bad));
    }
  }
  vereda::checks::Checks goals;
  std::vector<size_t> indices;
  for (const auto &c : extra) {
    auto bad = t.boolean(false);
    if (auto it = step.goals.find(c.header); it != step.goals.end())
      for (const auto &output : it->second)
        if (auto failure = vereda::walker::candidateViolationAt(c, output, t))
          bad = t.lor(bad, *failure);
    indices.push_back(goals.size());
    goals.push_back({vereda::checks::Property::Assertion, {}, "candidate preservation",
                     "", 0, t.land(premise, bad)});
  }
  if (t.hasAbstractDivisions() || t.hasAbstractFloatingPoint())
    return;
  vereda::solver::Verdict checked;
  checked.status.assign(goals.size(), vereda::solver::Status::NotChecked);
  vereda::solver::refuteRemaining(t, goals, checked, indices);
  size_t n = 0;
  llvm::erase_if(extra, [&](const auto &c) {
    if (checked.status[n++] != vereda::solver::Status::Fails)
      return false;
    info() << "Dropped loop invariant candidate " << c.describe(slots)
           << " on the original transition\n";
    return true;
  });
}

// Termination needs progress, not just preservation of safety checks.
static bool hasSafetyStep() {
  return property == Property::All || property == Property::UnreachCall ||
         property == Property::NoOverflow || property == Property::ValidFree ||
         property == Property::ValidMemSafety || property == Property::ValidMemCleanup;
}

// The existing finite-cut progression doubles the last walked bound, rounded
// onto the configured k-step sequence. Its last configured bound is never
// skipped. Share that same window with finite tails in the walker.
static unsigned nextDoublingBound(unsigned bound) {
  if (!bound)
    return 0;
  uint64_t step = kStep;
  uint64_t last = unlimitedKSteps ? UINT_MAX : maxKStep.getValue();
  if (last <= bound)
    return 0;
  last = bound + ((last - bound) / step) * step;
  if (last <= bound)
    return 0;
  uint64_t next = uint64_t(bound) + ((uint64_t(bound) + step - 1) / step) * step;
  return static_cast<unsigned>(std::min(next, last));
}

static cl::opt<unsigned> foldedTermBudget(
    "folded-term-budget", cl::init(1024),
    cl::desc("Logical term and retained-state allowance for folded loop extensions (0 disables extensions)"), cl::cat(veredaOptions));

static unsigned boundedUnrollLimit(unsigned bound) {
  constexpr unsigned MaxBoundedUnroll = 1024;
  if (!incrementalBMC)
    return bound ? 0u : MaxBoundedUnroll;
  if (unlimitedKSteps)
    return MaxBoundedUnroll;
  return maxKStep > 1 ? std::min(MaxBoundedUnroll, maxKStep.getValue() - 1) : 0u;
}

// A model of the original step can guide proposal selection. Only concrete
// integers survive this step, never references into a previous solver.
using HeaderStates = std::map<const BasicBlock *, std::vector<vereda::analysis::CandidateValues>>;
struct StepInputs : HeaderStates {
  // The same states over the inputs of each header's branch facts.
  HeaderStates branches;
};

// Reuse the solved depth-one walk to sample the image of a proposed
// affine hull. No retained terms escape the solver and neither SAT nor
// UNSAT here discharges an induction obligation.
static void sampleAffineImages(BMCState &state, const StepInputs &failed,
                               std::vector<vereda::analysis::Candidate> &out) {
  using namespace vereda;
  auto &t = state.terms;
  if (t.hasAbstractDivisions() || t.hasAbstractFloatingPoint())
    return;
  auto &step = state.transition;
  for (const auto &[header, points] : failed) {
    // Do not spend more queries on a model already ruled out by the
    // static affine pass. Those equations are checked below as usual.
    if (llvm::any_of(out, [&](const auto &c) {
          return c.header == header && llvm::any_of(points, [&](const auto &point) {
            return analysis::refutedByValues(c, point);
          });
        }))
      continue;
    auto start = step.entryValues.find(header);
    auto inputs = step.hypotheses.find(header), outputs = step.goals.find(header);
    if (start == step.entryValues.end() || inputs == step.hypotheses.end() ||
        outputs == step.goals.end())
      continue;
    auto successor = [&](ArrayRef<analysis::Candidate> claims, analysis::CandidateValues &values) {
      auto premise = t.boolean(true);
      for (const auto &visit : inputs->second)
        for (const auto &c : claims) {
          auto bad = walker::candidateViolationAt(c, visit, t);
          if (!bad)
            return true; // Missing image, abandon this family.
          premise = t.land(premise, t.lnot(*bad));
        }
      for (const auto &visit : outputs->second) {
        auto violation = t.boolean(false);
        for (const auto &c : claims) {
          auto bad = walker::candidateViolationAt(c, visit, t);
          if (!bad)
            return true;
          violation = t.lor(violation, *bad);
        }
        auto query = t.land(premise, violation);
        if (t.isFalse(query))
          continue;
        t.observeLayout(query);
        auto &solver = t.solver();
        auto result = encode::checked(solver,
            solver.checkSatAssuming(t.withChainOrder({t.solverTerm(query)})));
        if (result == camada::CheckResult::UNSAT)
          continue;
        if (result == camada::CheckResult::SAT) {
          vereda::solver::Model model(solver, t);
          for (const auto &[v, x] : visit.values)
            if (isa<PHINode>(v))
              if (auto *bits = model.value(x))
                values.try_emplace(v, *bits);
        }
        return true;
      }
      return false;
    };
    auto learned = analysis::sampledAffineCandidates(*header, start->second, points, successor);
    out.insert(out.end(), std::make_move_iterator(learned.begin()),
               std::make_move_iterator(learned.end()));
  }
}

// Learns the branch facts of the headers a failed step started from. A claim
// is asked for only to exclude a state that breaks the property or another
// claim, so what it proposes is what a proof uses. As in sampleAffineImages,
// no answer discharges an obligation: the next step checks every proposal.
static std::vector<vereda::analysis::Candidate>
learnBranchFacts(vereda::walker::ModuleCache &cache, const StepInputs &failed, BMCState &blocked,
                 ArrayRef<vereda::analysis::Candidate> known,
                 function_ref<BMCState *(const BasicBlock *)> stepOf) {
  using namespace vereda;
  using analysis::BranchFacts;
  using analysis::CandidateValues;
  using encode::Term;
  // A visit over the inputs of a header's facts, its guard kept aside, with
  // the terms of their private instructions on it.
  struct Visit {
    const BasicBlock *header;
    Term guard;
    walker::Candidates::BaseVisit at;
    std::vector<Term> terms;
  };
  using Visits = std::vector<Visit>;
  auto collect = [&](BMCState &state, const walker::CandidateTransition::Visits &from,
                     const BasicBlock *header) {
    Visits out;
    if (auto it = from.find(header); it != from.end())
      for (auto visit : it->second) {
        auto guard = std::exchange(visit.guard, state.terms.boolean(true));
        visit.values.merge(visit.fixed);
        for (const auto &[v, leaf] : cache.branchFacts(*header).inputs())
          if (!visit.values.contains(v))
            return Visits();
        out.push_back({header, guard, std::move(visit), {}});
      }
    return out;
  };
  // A walked step: the arbitrary states of its own header, then of the others.
  struct Step {
    BMCState *state;
    Visits inputs;
  };
  auto usable = [](BMCState *state) {
    return state && !state->terms.hasAbstractDivisions() && !state->terms.hasAbstractFloatingPoint();
  };
  auto stepFor = [&](BMCState &state) {
    Step step{&state, {}};
    auto &transition = state.transition;
    for (bool own : {true, false})
      for (const Function &f : *transition.hypotheses.begin()->first->getModule())
        for (const BasicBlock &b : f)
          if (transition.goals.contains(&b) == own)
            llvm::append_range(step.inputs, collect(state, transition.hypotheses, &b));
    return step;
  };
  if (!usable(&blocked) || blocked.transition.hypotheses.empty())
    return {};
  Step last = stepFor(blocked);
  // The step whose back edge returns to each header with claims.
  struct Loop {
    const BasicBlock *header;
    BranchFacts &facts;
    Step step;
    Visits entries, outputs;
  };
  std::vector<std::unique_ptr<Loop>> loops;
  std::set<const BasicBlock *> refused;
  auto loopOf = [&](const BasicBlock *header) -> Loop * {
    for (auto &loop : loops)
      if (loop->header == header)
        return loop.get();
    if (refused.contains(header))
      return nullptr;
    auto *state = stepOf(header);
    if (usable(state) && !state->transition.hypotheses.empty()) {
      auto &facts = cache.branchFacts(*header);
      auto loop = std::make_unique<Loop>(Loop{header, facts, stepFor(*state),
                                              collect(*state, state->transition.entries, header),
                                              collect(*state, state->transition.goals, header)});
      if (!loop->entries.empty() && !loop->outputs.empty()) {
        facts.add(known);
        return loops.emplace_back(std::move(loop)).get();
      }
    }
    refused.insert(header);
    return nullptr;
  };

  auto violated = [&](BMCState &state, Visit &visit, ArrayRef<BranchFacts::Claim> claims) {
    auto &t = state.terms;
    auto any = t.boolean(false);
    if (claims.empty())
      return any;
    auto &facts = cache.branchFacts(*visit.header);
    auto &enc = *state.encoder;
    auto path = std::exchange(enc.facts, {});
    auto *outside = std::exchange(enc.outsideInputs, nullptr);
    auto mark = enc.markBindings();
    for (const auto &[v, leaf] : facts.inputs())
      enc.bind(leaf, visit.at.values.at(v));
    for (auto [n, i] : llvm::enumerate(facts.instructions())) {
      if (n < visit.terms.size()) {
        enc.bind(i, visit.terms[n]);
        continue;
      }
      enc.encode(*i);
      visit.terms.push_back(enc.value(i));
    }
    auto onSide = t.boolean(false);
    for (auto [n, c] : llvm::enumerate(claims)) {
      Term bad = t.boolean(false);
      if (c.fact.linear) {
        if (auto broken = walker::candidateViolationAt(*c.fact.linear, visit.at, t))
          bad = *broken;
      } else
        bad = t.lnot(enc.value(c.fact.test));
      onSide = t.lor(onSide, bad);
      if (n + 1 < claims.size() && claims[n + 1].guard == c.guard && claims[n + 1].truth == c.truth)
        continue;
      if (c.guard)
        onSide = t.land(onSide, c.truth ? enc.value(c.guard) : t.lnot(enc.value(c.guard)));
      any = t.lor(any, std::exchange(onSide, t.boolean(false)));
    }
    enc.restoreBindings(mark);
    enc.outsideInputs = outside;
    enc.facts = std::move(path);
    return any;
  };
  // Look for a state of the step where query holds and so do the claims at
  // its headers, but for one it has not reached. Claim whatever excludes the
  // states found. Known is false if the solver cannot tell; the result is the
  // target visit of a state that no fact excludes.
  enum class Answer { None, Found, Unknown };
  auto search = [&](Step &step, Term query, const Visit *target, const BasicBlock *unreached,
                    CandidateValues &found, bool follow = false) {
    auto &t = step.state->terms;
    auto &solver = t.solver();
    while (true) {
      auto all = query;
      if (!follow)
        for (Visit &visit : step.inputs)
          if (visit.header != unreached)
            all = t.land(all, t.lnot(t.land(visit.guard, violated(*step.state, visit,
                                     cache.branchFacts(*visit.header).claims()))));
      if (t.isFalse(all))
        return Answer::None;
      t.observeLayout(all);
      auto result = encode::checked(solver,
          solver.checkSatAssuming(t.withChainOrder({t.solverTerm(all)})));
      if (result == camada::CheckResult::UNSAT)
        return Answer::None;
      if (result != camada::CheckResult::SAT)
        return Answer::Unknown;
      auto read = [&](vereda::solver::Model &model, const Visit &visit) {
        CandidateValues values;
        for (const auto &[v, leaf] : cache.branchFacts(*visit.header).inputs())
          if (auto *bits = model.value(visit.at.values.at(v)))
            values.try_emplace(v, *bits);
        return values;
      };
      std::vector<std::pair<const BasicBlock *, CandidateValues>> states;
      {
        vereda::solver::Model model(solver, t);
        if (target)
          found = read(model, *target);
        if (!follow)
          for (Visit &visit : step.inputs)
            if (visit.header != unreached && model.reaches(visit.guard))
              states.emplace_back(visit.header, read(model, visit));
      }
      if (llvm::none_of(states, [&](const auto &state) {
            return loopOf(state.first) && cache.branchFacts(*state.first).exclude(state.second);
          }))
        return Answer::Found;
    }
  };

  // The states the solved step failed from, or an equal choice of its own.
  if (llvm::none_of(last.inputs, [&](const Visit &visit) {
        auto states = failed.branches.find(visit.header);
        return states != failed.branches.end() &&
               llvm::any_of(states->second, [&](const auto &state) {
                 return loopOf(visit.header) && cache.branchFacts(*visit.header).exclude(state);
               });
      }))
    return {};
  auto count = [&] {
    size_t n = 0;
    for (auto &loop : loops)
      n += loop->facts.claims().size();
    return n;
  };
  // Look for a state that breaks a claim of the loop, on entry or after an
  // iteration, and weaken its facts to admit it. Unknown if the solver cannot
  // tell or no fact changes.
  auto refute = [&](Loop &loop) {
    auto &t = loop.step.state->terms;
    CandidateValues state;
    auto find = [&](Visits &visits, const BasicBlock *unreached) {
      for (Visit &visit : visits)
        if (auto answer = search(loop.step,
                                 t.land(visit.guard, violated(*loop.step.state, visit,
                                                              loop.facts.claims())),
                                 &visit, unreached, state);
            answer != Answer::None)
          return answer;
      return Answer::None;
    };
    auto answer = find(loop.entries, loop.header);
    if (answer == Answer::None)
      answer = find(loop.outputs, nullptr);
    if (answer != Answer::Found)
      return answer;
    if (!loop.facts.admit(state))
      return Answer::Unknown;
    // Any few states satisfy some equation. So the facts must also hold after
    // an iteration from each state seen, which is easy to decide.
    std::vector<CandidateValues> seen{state};
    while (!seen.empty()) {
      auto from = t.boolean(true);
      for (Visit &input : loop.step.inputs)
        if (input.header == loop.header)
          for (const auto &[v, value] : seen.back()) {
            auto x = input.at.values.at(v);
            from = t.land(from, x.isBool() ? (value.isOne() ? x : t.lnot(x)) : t.eq(x, t.bv(value)));
          }
      answer = Answer::None;
      auto facts = loop.facts.standing();
      for (Visit &output : loop.outputs)
        if (answer == Answer::None)
          answer = search(loop.step,
                          t.land(from, t.land(output.guard,
                                              violated(*loop.step.state, output, facts))),
                          &output, nullptr, state, /*follow=*/true);
      if (answer == Answer::None)
        seen.pop_back();
      else if (answer == Answer::Found && loop.facts.admit(state))
        seen.push_back(state);
      else
        return Answer::Unknown;
    }
    return Answer::Found;
  };
  // Whether every claim holds, once those that do not are weakened. A search
  // can add claims to any loop, and weaker claims support less.
  auto settle = [&] {
    for (bool changed = true; std::exchange(changed, false);)
      for (size_t n = 0; n < loops.size(); ++n) {
        size_t before = count();
        auto answer = refute(*loops[n]);
        if (answer == Answer::Unknown)
          return false;
        changed |= answer == Answer::Found || count() != before;
      }
    return true;
  };
  // Claims exclude the states that break the property, until no more help.
  for (size_t before = 0; before != count();) {
    if (!settle())
      return {};
    before = count();
    CandidateValues unused;
    if (blocked.transition.violation)
      search(last, blocked.transition.violation, nullptr, nullptr, unused);
  }
  std::vector<analysis::Candidate> out;
  for (auto &loop : loops)
    llvm::append_range(out, loop->facts.candidates());
  return out;
}

// Failed steps can contain states that lead to a violation yet are
// unreachable from entry. Close those states under one-step predecessors
// and let the normal candidate path independently check the complement.
static void backwardProposal(BMCState &state, ArrayRef<vereda::analysis::Candidate> known,
                             std::vector<vereda::analysis::Candidate> &out) {
  using namespace vereda;
  auto &step = state.transition;
  if (!step.violation || step.hypotheses.size() != 1)
    return;
  auto &[header, inputs] = *step.hypotheses.begin();
  auto it = step.goals.find(header);
  if (inputs.size() != 1 || it == step.goals.end() || it->second.size() != 1)
    return;
  auto &output = it->second.front();
  DenseMap<const Value *, unsigned> widths;
  for (auto &c : known)
    if (c.header == header && c.terms.size() == 1 && c.terms.front().second.isOne() &&
        !c.ifSignedLE && !c.condition && !c.modulus && c.allowed.size() == 1 && !c.allowed.front().isEmptySet())
      widths[c.terms.front().first] = c.allowed.front().getUnsignedMax().getActiveBits();
  SmallVector<encode::RegisterImage, 8> registers;
  SmallVector<std::pair<const PHINode *, unsigned>, 16> bits;
  for (auto &p : header->phis()) {
    if (!p.getType()->isIntegerTy())
      continue;
    auto x = inputs.front().values.find(&p), y = output.values.find(&p);
    if (x == inputs.front().values.end() || y == output.values.end())
      return;
    unsigned width = p.getType()->getIntegerBitWidth();
    if (width > analysis::MaxSavedFacts - bits.size() || x->second.width() != width)
      return;
    if (auto w = widths.find(&p); w != widths.end())
      width = std::min(width, w->second);
    registers.push_back({x->second, y->second, width});
    for (unsigned i = 0; i < p.getType()->getIntegerBitWidth(); ++i)
      bits.emplace_back(&p, i);
  }
  if (bits.empty())
    return;
  auto diagram = encode::backwardInvariant(state.terms, registers, output.guard, step.violation,
                                           analysis::MaxSavedFacts);
  if (diagram.empty())
    return;
  // Use private arguments so synthesizing the expression never changes
  // use lists in the verified program. The step rebinds them at each visit.
  auto &ctx = header->getContext();
  auto expression = std::make_shared<analysis::WitnessExpression>();
  auto storage = std::make_shared<analysis::ProposalInstructions>();
  DenseMap<const Value *, Value *> leaves;
  SmallVector<Value *, 16> conditions(bits.size());
  SmallVector<Value *, 16> values{ConstantInt::getFalse(ctx), ConstantInt::getTrue(ctx)};
  auto emit = [&](Instruction *inst) {
    storage->values.push_back(inst);
    return inst;
  };
  for (auto [bit, low, high] : diagram) {
    auto &test = conditions[bit];
    if (!test) {
      auto [p, idx] = bits[bit];
      auto *ty = p->getType();
      auto &input = leaves[p];
      if (!input) {
        storage->inputs.push_back(std::make_shared<Argument>(ty));
        input = storage->inputs.back().get();
        expression->inputs.emplace_back(input, p);
      }
      test = input;
      if (!ty->isIntegerTy(1)) {
        auto *bitMask = ConstantInt::get(ty, APInt::getOneBitSet(ty->getIntegerBitWidth(), idx));
        auto *masked = emit(BinaryOperator::CreateAnd(input, bitMask));
        test = emit(new ICmpInst(ICmpInst::ICMP_NE, masked, ConstantInt::get(ty, 0)));
      }
    }
    values.push_back(emit(SelectInst::Create(test, values[high], values[low])));
  }
  expression->origin = "backward Boolean invariant";
  expression->result = values.back();
  expression->instructions = storage->values;
  expression->ownedInstructions = std::move(storage);
  analysis::Candidate candidate{header};
  candidate.witness = std::move(expression);
  out.push_back(std::move(candidate));
}

// Test the whole new family together: a supporting bound may be needed
// for another projection to be inductive, even across nested headers.
// If the other lazy producers already cover the model, look for a new
// unary dimension (range or congruence) excluding it. These are missing
// hypotheses that can make a relational claim inductive. Never use the
// sample as proof, nor allocate new solver terms to complete a sample.
static bool strengthenStep(const StepInputs &inputs,
                           ArrayRef<vereda::analysis::Candidate> original,
                           ArrayRef<vereda::analysis::Candidate> queued,
                           ArrayRef<vereda::analysis::Candidate> projections) {
  auto excludes = [&](const auto &c) {
    auto it = inputs.find(c.header);
    return it != inputs.end() && llvm::any_of(it->second, [&](const auto &point) {
      return vereda::analysis::refutedByValues(c, point);
    });
  };
  bool blocked = llvm::any_of(queued, excludes);
  for (const auto &c : projections) {
    auto it = inputs.find(c.header);
    if (it == inputs.end())
      continue;
    for (const auto &point : it->second)
      for (const auto &[v, a] : c.terms)
        if (!point.contains(v))
          return true;
    // A queued equality or stronger congruence may fail preservation.
    // Keep its independently checked residue even if this sample satisfies
    // it: the stronger claim can mask the need for that supporting fact.
    if (c.modulus && llvm::any_of(queued, [&](const auto &prior) {
          return (!prior.modulus ||
                  prior.modulus->getBitWidth() != c.modulus->getBitWidth() ||
                  *prior.modulus != *c.modulus) &&
                 vereda::analysis::coversOctagon(prior, c);
        }))
      return true;
    if (!excludes(c))
      continue;
    if (!blocked)
      return true;
    if (c.terms.size() != 1)
      continue;
    // Coordinates such as x - start describe just x when start is a
    // fixed SSA input, even when the initial value is symbolic. Two
    // changing cells or header phis are a distinct relational direction.
    auto represented = [&](const auto &prior) {
      if (prior.header != c.header || prior.ifSignedLE || prior.condition || prior.witness ||
          prior.positiveProduct || prior.prefixStore || prior.allowed.empty() ||
          bool(prior.modulus) != bool(c.modulus))
        return false;
      bool found = false;
      for (const auto &[v, coefficient] : prior.terms) {
        if (v == c.terms.front().first) {
          if (found || (!coefficient.isOne() &&
                        (c.modulus || !coefficient.isAllOnes())))
            return false;
          found = true;
        } else if (prior.cell(v) || isa<GlobalVariable, AllocaInst>(v) ||
                   (isa<PHINode>(v) && cast<PHINode>(v)->getParent() == c.header)) {
          return false;
        }
      }
      return found;
    };
    if (llvm::none_of(original, represented) && llvm::none_of(queued, represented))
      return true;
  }
  return false;
}

// Tries to refute checks in turn by interval arithmetic over boxes of their
// inputs. One refuted cannot fail under everything asserted.
static vereda::solver::BoxResult tryBoxes(vereda::encode::Terms &terms,
                                          ArrayRef<const vereda::checks::Check *> checks,
                                          bool branch, function_ref<raw_ostream &()> log,
                                          function_ref<std::optional<bool>(size_t)> confirm = {}) {
  vereda::util::Stopwatch time;
  std::vector<camada::SMTExprRef> claims;
  for (const auto *c : checks)
    claims.push_back(terms.solverTerm(c->violated));
  auto r = vereda::solver::refuteByBoxes(terms.solver(), claims, branch, confirm);
  const char *names[] = {"refuted", "reached", "open"};
  log() << (branch ? "Branching float boxes: " : "Float boxes: ") << names[r.kind] << ", "
        << r.boxes << " boxes, " << r.inputs << " inputs, " << r.nodes << " nodes, " << time.elapsed() << "\n";
  outs().flush();
  return r;
}

// Only the choice of transitions survives. The new depth builds its own
// solver and checks entry and preservation under the current candidates.
struct InnerRefinement {
  const BasicBlock *header;
  unsigned depth;
  bool hypotheses, comparisons;
};

enum class BaseYield { Fold, History, ResumeMemory, InnerCut, Exact };

// A separate solver keeps arbitrary-state hypotheses out of the reachable
// base case. A satisfiable step is never a program counterexample.
// A candidate (analysis/candidates.h) whose check fails is dropped, and the
// step is walked again at the same bound without it, until none fails.
// During this invocation replacements and hypothesis refinements select each
// inner header at most once. Other retries drop a candidate from a finite family.
static Expected<bool> inductiveStep(Function &fn, vereda::walker::ModuleCache &cache,
                                    unsigned k, std::unique_ptr<BMCState> &retained,
                                    bool &unavailable, vereda::walker::Candidates &candidates,
                                    const vereda::walker::InductionCalls::Path &path,
                                    const BasicBlock *header, size_t loop, size_t invocation,
                                    bool *abstracted = nullptr, bool linearOnly = false,
                                    bool propertyFirst = false,
                                    std::optional<StepInputs> *sample = nullptr,
                                    bool witnessReplay = false,
                                    function_ref<bool(BaseYield)> advanceBase = {},
                                    std::vector<InnerRefinement> *hints = nullptr,
                                    unsigned yieldAt = 0, bool coveredEntry = false,
                                    bool walkOnly = false) {
  auto stepInfo = [&]() -> raw_ostream & {
    if (witnessReplay)
      return info() << "Witness replay: ";
    return info();
  };
  if (abstracted)
    *abstracted = false;
  if (unavailable)
    return false;
  // The arbitrary header already needs an older allocation identity.
  // More backedges cannot discharge that obligation. Keep checking the
  // reachable base and retry the step if new hypotheses replace it.
  if (retained && retained->transition.missingHistory && !dumpSMTOnly && !dumpSMTToo)
    return false;
  if (!hasSafetyStep())
    return false;
  ModuleSlotTracker candidateSlots(fn.getParent(), false);
  std::vector<const BasicBlock *> abstractInner;
  struct RecordAbstracted {
    bool *out;
    const std::vector<const BasicBlock *> &abstractInner;
    ~RecordAbstracted() {
      if (out)
        *out = !abstractInner.empty();
    }
  } recordAbstracted{abstracted, abstractInner};
  std::vector<const BasicBlock *> candidateInner;
  auto addBounds = [&](const BasicBlock *inner) {
    if (!is_contained(candidates.boundHeaders, inner)) {
      candidates.boundHeaders.push_back(inner);
      for (auto &c : vereda::analysis::recurrenceBoundCandidates(*inner))
        candidates.innerBounds.push_back(std::move(c));
    }
  };
  auto addComparisons = [&](const BasicBlock *inner) {
    if (is_contained(candidates.comparisonHeaders, inner))
      return false;
    candidates.comparisonHeaders.push_back(inner);
    auto proposals = vereda::analysis::comparisonCandidates(*inner);
    if (proposals.empty())
      return false;
    for (auto &c : proposals)
      candidates.innerBounds.push_back(std::move(c));
    return true;
  };
  if (hints)
    for (const auto &hint : *hints) {
      if (hint.depth >= k)
        continue;
      abstractInner.push_back(hint.header);
      if (hint.hypotheses) {
        candidateInner.push_back(hint.header);
        addBounds(hint.header);
        if (hint.comparisons)
          addComparisons(hint.header);
      }
    }
  bool reuse = !abstractInner.empty();
  if (reuse) {
    stepInfo() << "Rechecking inner transitions at bound " << k << "\n";
    retained.reset();
  }
  bool inductInner = false;
  bool tryPartial = !header && !dumpSMTOnly && !dumpSMTToo &&
                    property == Property::UnreachCall && !multiProperty;
  bool initialQuery = true;
  std::optional<SmallVector<const GlobalVariable *, 8>> sampleGlobals;
  // A candidate refuted while an inner loop is replaced by its transition
  // may fail only against that overapproximation. If the step still does
  // not hold, the next bound gets it back and checks it again, now with the
  // inner loop perhaps unrolled; a candidate is never assumed unchecked.
  std::vector<std::pair<size_t, vereda::analysis::Candidate>> suspended;
  auto restore = [&] {
    if (suspended.empty())
      return;
    for (auto &[index, c] : reverse(suspended))
      candidates.list.insert(candidates.list.begin() + index, std::move(c));
    suspended.clear();
    candidates.checks.clear();
    retained.reset();
  };
  struct BaseFinished {};
  bool keepPreserved = false;
  unsigned rounds = 0;
  try {
    for (;;) {
      if (!std::exchange(keepPreserved, false))
        candidates.preserved.clear();
      ++rounds;
      if (!retained || !retained->resumable()) {
        candidates.evidence.clear();
        candidates.headers.clear();
        auto inconclusiveStep = retained ? std::move(retained->inconclusiveStep) : std::nullopt;
        auto created = vereda::solver::create(solverKind, true, /*inductionStep=*/true);
        if (!created) {
          consumeError(created.takeError());
          unavailable = true;
          return false;
        }
        retained = std::make_unique<BMCState>(std::move(*created), fn,
                                            ubUninitCheck && property == Property::All);
        retained->memory->useEndpointDisjointness();
        retained->inconclusiveStep = std::move(inconclusiveStep);
        candidates.checks.clear();
        candidates.innerChecks.clear();
      }
      auto &state = *retained;
      // Exact refinement can publish backend expressions in a temporary scope.
      state.terms.publishLayout();
      state.terms.abstractDivisions();
      bool prefixes = any_of(candidates.list, [](const auto &c) { return c.prefixStore != nullptr; });
      if (prefixes)
        state.terms.preserveProductWidths();
      if (none_of(candidates.list, [](const auto &c) { return c.positiveProduct.has_value(); }))
        state.terms.abstractProducts(prefixes, any_of(candidates.list, [](const auto &c) {
          return c.witness && c.witness->productRecurrence;
        }));
      if (state.resumable())
        stepInfo() << "Resuming inductive step at bound " << k << "\n";
      vereda::walker::Options opts;
      opts.moduleCache = &cache;
      opts.unwind = k;
      if (!unwind && unwindSetName.empty())
        opts.maxBoundedUnroll = boundedUnrollLimit(k);
      opts.foldedTermBudget = foldedTermBudget;
      opts.inductionStorageStop = &inductionStorageStop;
      opts.refuseCallbacks = refuseCallbacks;
      opts.property = property;
      opts.forceMallocSuccess = forceMallocSuccess;
      opts.userAddresses = userAddresses;
      opts.showIterations = false;
      opts.summarise = !noSummarizeArrayLoops;
      opts.pointerCheck = ubPointerCheck;
      opts.memoryLeakCheck = memoryLeakCheck;
      opts.noReachableMemoryLeak = noReachableMemoryLeak;
      opts.vlaSizeCheck = vlaSizeCheck;
      opts.unlimitedScanfCheck = unlimitedScanfCheck;
      opts.assertions = !noAssertions;
      opts.multiProperty = multiProperty;
      opts.uninitCheck = ubUninitCheck && property == Property::All;
      opts.pragmaBounds = false;
      opts.induction = k;
      opts.simplePath = simplePath;
      opts.candidates = &candidates;
      if (sample) {
        sample->reset();
        state.transition.samples.emplace();
      }
      // The walker records header samples only at depth one. It also
      // reports uncovered heap observations through this transition,
      // including when a retired loop forces a fresh, deeper step.
      if (k != 1 || abstractInner.empty() || sample)
        opts.candidateTransition = &state.transition;
      opts.inductionHeader = header;
      opts.coveredEntry = coveredEntry;
      opts.arbitraryHeader = &state.arbitraryHeader;
      opts.inductionPath = path;
      opts.finishedBounds = &finishedBounds;
      opts.abstractInner = abstractInner;
      opts.candidateInner = candidateInner;
      opts.inductInner = inductInner;
      if (tryPartial && initialQuery)
        opts.partialInner = &state.partialInner;
      initialQuery = false;
      opts.entryProbes = &state.entryProbes;
      opts.entryChecks = &state.entryChecks;
      opts.innerCuts = &state.innerCuts;
      if (!state.walk)
        state.walk = std::make_unique<vereda::walker::Incremental>(
            fn, opts, *state.encoder, *state.memory, state.checks, state.trace);
      stepInfo() << "Walking inductive step k = " << k << "\n";
      outs().flush();
      vereda::util::Stopwatch walkTime;
      // An inner loop may fold past the current depth. When it reaches
      // the next base bound, let the reachable walk catch up. Give the
      // first walk one such yield, retaining every step obligation.
      auto onFold = [&](unsigned iteration) {
        if (yieldAt && iteration >= yieldAt) {
          yieldAt = 0;
          if (advanceBase(BaseYield::Fold))
            throw BaseFinished{};
        }
      };
      // A historical read adds an independent value to the arbitrary
      // state. Give the exact prefix one configured step at each new
      // load site in the first walk. Repeated visits to a site do not
      // advance it again. Only a terminal base verdict cancels the step.
      SmallPtrSet<const Instruction *, 16> historical;
      auto onHistory = [&](const Instruction *load) {
        if (!historical.insert(load).second)
          return;
        if (std::getenv("VEREDA_TRACE_QUERIES")) {
          auto loc = vereda::ir::location(*load);
          stepInfo() << "Historical load site: " << historical.size() << " in "
                     << loc.function << " line " << loc.line << "\n";
          outs().flush();
        }
        if (advanceBase(BaseYield::History))
          throw BaseFinished{};
      };
      Error e = yieldAt ? state.walk->advance(k, onFold, onHistory) : state.walk->advance(k);
      yieldAt = 0;
      if (e) {
        unavailable = abstractInner.empty();
        stepInfo() << "Inductive step unavailable: " << toString(std::move(e)) << "\n";
        retained.reset();
        return false;
      }
      stepInfo() << "Inductive step walk time: " << walkTime.elapsed() << " ("
             << state.checks.size() << " checks, " << state.encoder->symbolCount()
             << " symbols, " << state.memory->objectCount() << " objects, "
             << state.memory->historyCount() << " historical objects, peak memory "
             << vereda::util::peakMemory() << ")\n";
      if (state.transition.missingHistory && !dumpSMTOnly && !dumpSMTToo) {
        stepInfo() << "Inductive step k = " << k << " inconclusive (historical allocation)\n";
        return false;
      }
      if (dumpSMTOnly || dumpSMTToo) {
        auto bad = state.terms.boolean(false);
        for (const auto &check : state.checks)
          bad = state.terms.lor(bad, check.violated);
        auto formula = state.terms.dumpExact(bad, /*inductionStep=*/true);
        std::string name = "step-k" + std::to_string(k);
        if (header)
          name += "-loop" + std::to_string(loop + 1);
        if (!path.empty())
          name += "-call" + std::to_string(invocation);
        if (!abstractInner.empty())
          name += "-inner" + std::to_string(abstractInner.size());
        if (!dump(name + ".smt2",
                  [&](raw_ostream &os) { os << formula; }))
          return createStringError(inconvertibleErrorCode(), "cannot write inductive step formula");
        if (!dump(name + ".claims.txt", [&](raw_ostream &os) {
              for (size_t i = 0; i < state.checks.size(); ++i) {
                const auto &check = state.checks[i];
                std::string expression;
                state.terms.solverTerm(check.violated)->dump(expression);
                os << "Check " << i << ": " << check.comment << " at " << check.loc.str()
                   << "\nViolation: " << expression << "\n\n";
              }
            }))
          return createStringError(inconvertibleErrorCode(), "cannot write inductive step claims");
        if (dumpSMTOnly)
          return false;
      }
      std::vector<bool> candidateIndices(state.checks.size());
      for (const auto *indices : {&candidates.checks, &candidates.innerChecks})
        for (size_t i : *indices)
          if (i != SIZE_MAX)
            candidateIndices[i] = true;
      auto candidateCheck = [&](size_t i) {
        return state.entryChecks.contains(i) || candidateIndices[i];
      };
      // The error calls are already proved unreachable. Only the claims, and
      // the cuts their preservation relies on, are left to check.
      if (witnessReplay)
        for (size_t i = 0; i < state.checks.size(); ++i)
          if (state.checks[i].comment == "reach_error" && !state.checks[i].isUnwinding() &&
              !candidateCheck(i))
            state.checks[i].violated = state.terms.boolean(false);
      // When finite base progress is available, first try the step only when
      // its safety goals are in the syntactic linear class. Candidate and cut
      // obligations still use the ordinary solver and refinement protocol.
      // No obligation or encoding is removed from a successful proof.
      if (linearOnly) {
        SmallVector<vereda::encode::Term, 16> roots;
        for (size_t i = 0; i < state.checks.size(); ++i)
          if (!state.checks[i].isUnwinding() && !candidateCheck(i))
            roots.push_back(state.checks[i].violated);
        if (state.terms.hasAbstractFloatingPoint() || state.terms.hasAbstractDivisions() ||
            !state.terms.linearStep(roots)) {
          stepInfo() << "Deferring nonlinear step obligations at bound " << k << "\n";
          return false;
        }
      }
      if (walkOnly)
        return false;
      // Solving the same formula again cannot change the answer. Only a first
      // round counts: a retry follows a refinement made within this call.
      std::optional<BMCState::StepQuery> query;
      if (rounds == 1 && !reuse && !sample && !witnessReplay && !dumpSMTOnly && !dumpSMTToo) {
        query.emplace(BMCState::StepQuery{
            {state.checks.size(), state.encoder->symbolCount(), state.memory->objectCount(),
             state.memory->historyCount()},
            propertyFirst, candidates.list, std::nullopt});
        if (state.inconclusiveStep && state.inconclusiveStep->sameWalk(*query)) {
          query->formula = state.formulaHash();
          if (query->formula == state.inconclusiveStep->formula) {
            stepInfo() << "Inductive step k = " << k << " inconclusive (same query as before)\n";
            return false;
          }
        }
      }
      stepInfo() << (witnessReplay ? "checking preservation k = " : "Solving inductive step k = ")
                 << k << "\n";
      outs().flush();
      vereda::util::Stopwatch solveTime;
      // Positions in candidates.list of every candidate refuted under the
      // current hypotheses. Once a candidate check fails, the first model
      // drops every candidate it violates, and any still-unchecked candidate
      // is queried individually on the same solver (each SAT model sweeping
      // the rest), avoiding a joined disjunction over holding candidates.
      // Fewer hypotheses never rescue a refuted candidate, so all are dropped
      // together. Only while no inner loop is replaced: a refined transition
      // can keep a candidate that its unrefined one refutes
      // (docs/survey/2026-12-09-batch-candidate-drop.md).
      std::vector<size_t> refuted;
      // Ids of the candidates whose preservation the last exact decision
      // proved for this whole walk, checked or already preserved.
      std::vector<uint64_t> held;
      std::vector<const GlobalVariable *> proposed;
      std::vector<BMCState::EntryBound> rejected;
      // If this is an abstract SAT result, the exact retry below
      // discards this model before observing the refined query.
      auto observe = [&](const vereda::checks::Check &check, vereda::solver::Model &model) {
        // Read the model before the solver scope closes. Refinement
        // starts over, so only the final model can change the proposals.
        if (!check.isUnwinding()) {
          for (auto &[i, key] : state.entryChecks)
            if (model.reaches(state.checks[i].violated))
              rejected.push_back(key);
          for (auto &[global, probe] : state.entryProbes)
            if (model.reaches(probe))
              proposed.push_back(global);
        }
        if (!sample || check.isUnwinding() || state.transition.samples->empty())
          return;
        auto &inputs = sample->emplace();
        for (auto &[h, visits] : *state.transition.samples)
          for (auto &visit : visits) {
            auto *guard = model.value(visit.guard);
            if (!guard) {
              sample->reset();
              return;
            }
            if (guard->isZero())
              continue;
            auto &values = inputs[h].emplace_back();
            for (auto &[v, x] : visit.values)
              if (auto *value = model.value(x))
                values.try_emplace(v, *value);
            auto &branch = inputs.branches[h].emplace_back(values);
            for (auto &[v, x] : visit.fixed)
              if (auto *value = model.value(x))
                branch.try_emplace(v, *value);
            if (!sampleGlobals) {
              sampleGlobals.emplace();
              for (auto &g : fn.getParent()->globals())
                if (vereda::analysis::octagonGlobal(g))
                  sampleGlobals->push_back(&g);
            }
            for (auto *g : *sampleGlobals)
              if (auto value = state.memory->knownGlobal(
                      visit.known, *g, [&](auto x) { return model.value(x); }))
                values.try_emplace(g, *value);
          }
      };
      auto decideStep = [&](bool exact) {
        proposed.clear();
        rejected.clear();
        held.clear();
        if (sample)
          sample->reset();
        refuted.clear();
        auto collect = [&](const vereda::checks::Check &claim, vereda::solver::Model &model) {
          observe(claim, model);
          for (size_t n = 0; n < candidates.checks.size(); ++n)
            if (size_t i = candidates.checks[n]; i != SIZE_MAX)
              if (const APInt *v = model.value(state.checks[i].violated); v && v->isOne())
                refuted.push_back(n);
        };
        if (abstractInner.empty()) {
          // An unrolled allocating prefix must close before its consumer
          // can prove anything. Test these mandatory cuts before solving
          // properties over the partial heap. Inner cuts are different:
          // they may still be replaced by a transition below.
          if (header && property == Property::NoOverflow && state.innerCuts.empty())
            for (const auto &cut : state.checks) {
              if (!cut.boundCut || !cut.loopHeader || state.terms.isFalse(cut.violated))
                continue;
              vereda::checks::Checks selected{cut};
              auto prefix = vereda::solver::decide(state.terms, selected, false, false, observe);
              if (prefix.kind != vereda::solver::Verdict::Safe) {
                if (prefix.check)
                  prefix.check = &cut;
                return prefix;
              }
            }
          // Even unchecked hypotheses strengthen the step. If an ordinary
          // property still fails under all of them, no subset can exclude
          // that counterexample. Checking their entry and preservation first
          // cannot turn this step into a proof; leave them for a step that
          // can use them, and let the reachable base case advance.
          using vereda::solver::Status;
          std::vector<Status> proved;
          if (propertyFirst && !exact) {
            vereda::checks::Checks properties;
            std::vector<size_t> positions;
            for (size_t i = 0; i < state.checks.size(); ++i)
              if (!state.checks[i].isUnwinding() && !candidateCheck(i)) {
                properties.push_back(state.checks[i]);
                positions.push_back(i);
              }
            auto property = vereda::solver::decide(state.terms, properties, false, false, observe);
            if (property.kind != vereda::solver::Verdict::Safe) {
              if (property.check)
                property.check = &state.checks[positions[property.check - properties.data()]];
              return property;
            }
            // Reuse final proofs only within this exact solver context. A
            // refinement or a new walk starts with an empty proof vector.
            if (!property.deferred && !state.terms.hasDeferredFreeOrder() &&
                !state.terms.hasAbstractDivisions() && !state.terms.hasAbstractFloatingPoint() &&
                is_contained(property.status, Status::Holds)) {
              proved.assign(state.checks.size(), Status::NotChecked);
              for (size_t i = 0; i < positions.size(); ++i)
                if (property.status[i] == Status::Holds)
                  proved[positions[i]] = Status::Holds;
            }
          }
          auto remaining = [&] {
            if (proved.empty())
              return vereda::solver::decide(state.terms, state.checks, false, false, collect);
            vereda::checks::Checks pending;
            std::vector<size_t> positions;
            for (size_t i = 0; i < state.checks.size(); ++i)
              if (proved[i] != Status::Holds) {
                pending.push_back(state.checks[i]);
                positions.push_back(i);
              }
            auto result = vereda::solver::decide(state.terms, pending, false, false, collect);
            if (result.check)
              result.check = &state.checks[positions[result.check - pending.data()]];
            for (size_t i = 0; i < positions.size(); ++i)
              proved[positions[i]] = result.status[i];
            result.status = std::move(proved);
            return result;
          };
          auto result = remaining();
          // A partial walk covers only a fragment of the step. A proof under
          // the retractable chain order is conditional.
          if (!state.partialInner && !state.terms.hasDeferredFreeOrder())
            for (size_t n = 0; n < candidates.list.size(); ++n) {
              size_t i = n < candidates.checks.size() ? candidates.checks[n] : SIZE_MAX;
              if (i != SIZE_MAX ? result.status[i] == vereda::solver::Status::Holds
                                : candidates.preserved.contains(candidates.list[n].id))
                held.push_back(candidates.list[n].id);
            }
          // Refute in a batch only on an exact model. The flags are read
          // after the solve, so they cover every term built so far.
          bool exactModel = exact || (!state.terms.hasAbstractDivisions() &&
                                      !state.terms.hasAbstractFloatingPoint());
          if (exactModel && result.kind == vereda::solver::Verdict::Violated &&
              is_contained(candidates.checks, size_t(result.check - state.checks.data()))) {
            for (size_t n : refuted)
              if (size_t i = candidates.checks[n]; i != SIZE_MAX)
                result.status[i] = vereda::solver::Status::Fails;
            vereda::solver::refuteRemaining(state.terms, state.checks, result, candidates.checks);
            refuted.clear();
            for (size_t n = 0; n < candidates.checks.size(); ++n)
              if (size_t i = candidates.checks[n];
                  i != SIZE_MAX && result.status[i] == vereda::solver::Status::Fails)
                refuted.push_back(n);
          }
          return result;
        }
        if (candidateInner.empty())
          return vereda::solver::decide(state.terms, state.checks, false, false, observe);
        // A failing property already makes the abstract step inconclusive.
        // Avoid proving hypotheses it cannot use. A successful step still
        // discharges every candidate before accepting its unwinding cuts.
        vereda::solver::Verdict result;
        for (unsigned phase : {0u, 1u, 2u}) {
          vereda::checks::Checks selected;
          std::vector<size_t> indices;
          for (size_t i = 0; i < state.checks.size(); ++i) {
            unsigned group = candidateCheck(i) ? 1 : state.checks[i].isUnwinding() ? 2 : 0;
            if (group == phase) {
              selected.push_back(state.checks[i]);
              indices.push_back(i);
            }
          }
          result = vereda::solver::decide(state.terms, selected, false, false, observe);
          if (result.kind != vereda::solver::Verdict::Safe) {
            if (result.check)
              result.check = &state.checks[indices[result.check - selected.data()]];
            return result;
          }
        }
        return result;
      };
      // Boxes first, since even the abstract query keeps exact additions. A
      // point reached is a model of the exact step. Branch only for a
      // fully executed loop, where the inputs still come from the
      // prefix. Splitting an arbitrary header state can be exponential.
      auto byBoxes = [&]() -> std::optional<vereda::solver::Verdict> {
        using vereda::solver::BoxResult;
        using vereda::solver::Status;
        if (state.partialInner || witnessReplay || !state.terms.hasFloatOperations())
          return {};
        // Before the scope: asking may release the chain order, whose
        // constraints must outlive the pop.
        state.terms.hasDeferredFreeOrder();
        state.solver->push();
        auto restore = scope_exit([&] { state.solver->pop(); });
        state.terms.constrainDivisions();
        state.terms.constrainFloatingPoint();
        // A property that fails ends the step, and a cut matters only once
        // they all hold. Look at candidates last.
        SmallVector<const vereda::checks::Check *> properties, others;
        for (size_t i = 0; i < state.checks.size(); ++i)
          if (!candidateCheck(i))
            (state.checks[i].isUnwinding() ? others : properties).push_back(&state.checks[i]);
        for (size_t i = 0; i < state.checks.size(); ++i)
          if (candidateCheck(i))
            others.push_back(&state.checks[i]);
        // What follows a failing property reads a model of the whole step.
        // The solver extends the point to one, or finds that none exists.
        auto confirm = [&](size_t i) {
          const auto &violated = properties[i]->violated;
          if (vereda::encode::checked(*state.solver, state.solver->checkSatAssuming(
                  state.terms.withChainOrder({state.terms.solverTerm(violated)}))) !=
              camada::CheckResult::SAT)
            return false;
          vereda::solver::Model model(*state.solver, state.terms);
          model.assumeTrue(violated);
          observe(*properties[i], model);
          return true;
        };
        function_ref<std::optional<bool>(size_t)> extend;
        if (sample || !state.entryProbes.empty())
          extend = confirm;
        vereda::solver::Verdict result;
        result.status.assign(state.checks.size(), Status::Holds);
        auto property = tryBoxes(state.terms, properties, !state.arbitraryHeader, stepInfo, extend);
        if (property.kind == BoxResult::Open)
          return {};
        if (property.kind == BoxResult::Reached) {
          result.kind = vereda::solver::Verdict::Violated;
          result.check = properties[property.claim];
          result.status.assign(state.checks.size(), Status::NotChecked);
          return result;
        }
        ArrayRef rest(others);
        while (!rest.empty()) {
          auto r = tryBoxes(state.terms, rest, /*branch=*/false, stepInfo);
          if (r.kind == BoxResult::Refuted)
            break;
          if (r.kind == BoxResult::Open) {
            if (!result.check)
              return {};
            break;
          }
          size_t i = rest[r.claim] - state.checks.data();
          rest = rest.drop_front(r.claim + 1);
          result.kind = vereda::solver::Verdict::Violated;
          if (!result.check)
            result.check = &state.checks[i];
          if (!candidateCheck(i))
            break;
          if (auto n = find(candidates.checks, i); n != candidates.checks.end())
            refuted.push_back(n - candidates.checks.begin());
        }
        if (result.check)
          result.status.assign(state.checks.size(), Status::NotChecked);
        return result;
      };
      auto boxed = byBoxes();
      auto verdict = boxed ? std::move(*boxed) : decideStep(/*exact=*/false);
      if (!boxed && verdict.kind == vereda::solver::Verdict::Violated &&
          !verdict.check->isUnwinding() && state.terms.refineFloatingPointNaNs())
        verdict = decideStep(/*exact=*/false);
      bool hasAbstract = !boxed && (state.terms.hasAbstractDivisions() ||
                                    state.terms.hasAbstractFloatingPoint());
      if (hasAbstract) {
        if (verdict.kind == vereda::solver::Verdict::Violated) {
          stepInfo() << (state.terms.hasAbstractFloatingPoint()
              ? "Inductive step FP abstraction SAT; solving exact step\n"
              : "Inductive step division abstraction SAT; solving exact step\n");
          // Refining an arbitrary-state division model supplies no reachable
          // prefix. Give the base its next configured bound once before the
          // exact division query; skip when the step has abstract FP, since
          // unrolling exact IEEE-754 operations in BMC is much heavier than
          // a single exact step.
          if (state.terms.hasAbstractDivisions() && !state.terms.hasAbstractFloatingPoint() &&
              advanceBase && advanceBase(BaseYield::Exact))
            return false;
          // Keep exact equations out of the next bound's abstract query.
          state.solver->push();
          state.terms.constrainDivisions();
          state.terms.constrainFloatingPoint();
          verdict = decideStep(/*exact=*/true);
          state.solver->pop();
        } else if (verdict.kind == vereda::solver::Verdict::Safe) {
          stepInfo() << (state.terms.hasAbstractFloatingPoint()
              ? "Inductive step FP abstraction UNSAT\n"
              : "Inductive step division abstraction UNSAT\n");
        }
      }
      state.transition.samples.reset();
      stepInfo() << "Inductive step solving time: " << solveTime.elapsed()
             << " (peak memory " << vereda::util::peakMemory() << ")\n";
      if (verdict.kind == vereda::solver::Verdict::Violated) {
        auto it = state.entryChecks.find(verdict.check - state.checks.data());
        if (it != state.entryChecks.end()) {
          // The selected check is known to fail even if model lookup
          // cannot evaluate it. Several invocations can share one key.
          rejected.push_back(it->second);
          for (auto key : rejected)
            if (candidates.rejectedEntryBounds.insert(key).second)
              stepInfo() << "Dropped unsigned entry bound on " << key.second->getName() << "\n";
          retained.reset();
          continue;
        }
      }
      // Try a stronger header only when it excludes a counterexample
      // to a safety goal. Include the same global in nested transitions
      // so an inner exit can establish the enclosing preservation check.
      if (verdict.kind == vereda::solver::Verdict::Violated &&
          !candidateCheck(verdict.check - state.checks.data()) && !proposed.empty()) {
        candidates.entryGlobals.insert(proposed.begin(), proposed.end());
        // More entry bounds only strengthen the hypotheses of the same
        // transition and candidate list, so every preservation proved here
        // still holds in the next walk.
        candidates.preserved.insert(held.begin(), held.end());
        if (!held.empty())
          stepInfo() << "Keeping " << held.size() << " preserved loop invariant candidates\n";
        keepPreserved = true;
        retained.reset();
        continue;
      }
      if (state.partialInner) {
        // Only a violated property can end this round early. A safe
        // fragment proves nothing about other visits, candidate checks
        // or cuts. Rebuild the complete step for all those outcomes.
        if (verdict.kind != vereda::solver::Verdict::Violated ||
            verdict.check->isUnwinding() ||
            candidateIndices[verdict.check - state.checks.data()]) {
          retained.reset();
          continue;
        }
      }
      auto failed = verdict.kind == vereda::solver::Verdict::Violated
                        ? find(candidates.checks, size_t(verdict.check - state.checks.data()))
                        : candidates.checks.end();
      if (failed != candidates.checks.end()) {
        if (size_t n = failed - candidates.checks.begin(); !is_contained(refuted, n))
          refuted = {n};
        for (size_t n : reverse(refuted)) {
          stepInfo() << (witnessReplay ? "refuted candidate " : "Dropped loop invariant candidate ")
                     << candidates.list[n].describe(candidateSlots)
                 << (candidates.list[n].witness ? ": refuted by induction check" : "") << "\n";
          if (!abstractInner.empty())
            suspended.push_back({n, candidates.list[n]});
        }
        // The model sweep records positions in ascending order. Compact
        // each parallel vector once, after recording the suspension order.
        auto compact = [&](auto &items) {
          size_t out = refuted.front();
          if (out >= items.size())
            return;
          auto drop = refuted.begin();
          for (size_t i = out; i < items.size(); ++i) {
            if (drop != refuted.end() && i == *drop)
              ++drop;
            else
              items[out++] = std::move(items[i]);
          }
          items.erase(items.begin() + out, items.end());
        };
        compact(candidates.list);
        compact(candidates.evidence);
        candidates.checks.clear();
        retained.reset();
        if (witnessReplay && candidates.list.empty())
          return false;
        continue;
      }
      auto innerFailed = verdict.kind == vereda::solver::Verdict::Violated
                             ? find(candidates.innerChecks, size_t(verdict.check - state.checks.data()))
                             : candidates.innerChecks.end();
      if (innerFailed != candidates.innerChecks.end()) {
        auto dropped = candidates.innerBounds.begin() + (innerFailed - candidates.innerChecks.begin());
        stepInfo() << (witnessReplay ? "refuted candidate " : "Dropped loop invariant candidate ")
                   << dropped->describe(candidateSlots) << "\n";
        candidates.innerBounds.erase(dropped);
        candidates.innerChecks.clear();
        retained.reset();
        continue;
      }
      bool holds = verdict.kind == vereda::solver::Verdict::Safe;
      // A deeper unrolling may close the cut without a transition. If
      // candidate elimination did not suffice, retry the ordinary walk
      // before proposing any further refinement or advancing the base.
      if (reuse && !holds)
        return false;
      if (holds && hints && !reuse)
        for (auto *inner : abstractInner) {
          auto old = find_if(*hints, [&](auto &hint) { return hint.header == inner; });
          if (old == hints->end())
            hints->push_back({inner, k, is_contained(candidateInner, inner),
                              is_contained(candidates.comparisonHeaders, inner)});
        }
      // decide checks ordinary properties before cuts. A failing inner cut
      // therefore means they all hold, and identifies the next loop to
      // replace. No SAT abstract step is a program counterexample.
      if (verdict.kind == vereda::solver::Verdict::Violated && verdict.check->isUnwinding()) {
        size_t index = verdict.check - state.checks.data();
        auto cut = find_if(state.innerCuts, [&](const auto &c) { return c.first == index; });
        if (cut != state.innerCuts.end() && !is_contained(abstractInner, cut->second)) {
          abstractInner.push_back(cut->second);
          stepInfo() << "Reachable inner cut; retrying with its transition in "
                 << cut->second->getParent()->getName() << ":" << cut->second->getName() << "\n";
          retained.reset();
          // A reachable inner cut leaves executions beyond the step's
          // unrolling. Give the base a chance to explore them before
          // switching to the abstract transition. Refining hypotheses
          // on that transition changes only the step. The same checked
          // base prefix covers its induction depth throughout.
          if (advanceBase && advanceBase(BaseYield::InnerCut))
            return false;
          continue;
        }
      }
      // Start with the unrestricted transition. Add checked hypotheses only
      // when its obligations need precision. Each retry refines one header;
      // no failed abstract obligation supplies a program counterexample.
      if (verdict.kind == vereda::solver::Verdict::Violated) {
        auto refine = find_if(abstractInner, [&](const auto *inner) {
          if (is_contained(candidateInner, inner))
            return false;
          addBounds(inner);
          auto atHeader = [&](const auto &c) { return c.header == inner; };
          return any_of(candidates.list, atHeader) || any_of(candidates.innerBounds, atHeader);
        });
        if (refine != abstractInner.end()) {
          candidateInner.push_back(*refine);
          stepInfo() << "Inconclusive inner transition; retrying with header candidates in "
                 << (*refine)->getParent()->getName() << ":" << (*refine)->getName() << "\n";
          retained.reset();
          continue;
        }
        // Conditional updates may defeat SCEV's bounds. Try comparisons only
        // after the existing refinement fails, and remember rejected proposals.
        auto compare = find_if(abstractInner, addComparisons);
        if (compare != abstractInner.end()) {
          if (!is_contained(candidateInner, *compare))
            candidateInner.push_back(*compare);
          stepInfo() << "Inconclusive inner transition; retrying with comparison candidates in "
                 << (*compare)->getParent()->getName() << ":" << (*compare)->getName() << "\n";
          retained.reset();
          continue;
        }
        // Relations across nested exits also need the enclosing headers.
        // Keep their rejection history separate, and try them only after the
        // existing inner refinements fail. The usual entry and back-edge
        // obligations check every proposal before the step can prove safety.
        bool relations = false;
        for (const BasicBlock *inner : abstractInner) {
          if (is_contained(candidates.relationalHeaders, inner))
            continue;
          auto proposals = vereda::analysis::relationalCandidates(*inner);
          std::vector<const BasicBlock *> generated{inner};
          for (auto &c : proposals) {
            if (is_contained(candidates.relationalHeaders, c.header))
              continue;
            if (!is_contained(generated, c.header))
              generated.push_back(c.header);
            auto &list = is_contained(abstractInner, c.header) ? candidates.innerBounds : candidates.list;
            if (none_of(list, [&](const auto &old) {
                  return old == c;
                })) {
              list.push_back(std::move(c));
              relations = true;
            }
          }
          for (const BasicBlock *generatedHeader : generated) {
            candidates.relationalHeaders.push_back(generatedHeader);
            if (!is_contained(abstractInner, generatedHeader))
              candidates.relationalOuterHeaders.push_back(generatedHeader);
            if (is_contained(abstractInner, generatedHeader) && !is_contained(candidateInner, generatedHeader))
              candidateInner.push_back(generatedHeader);
          }
        }
        if (relations) {
          stepInfo() << "Inconclusive inner transition; retrying with relational candidates\n";
          retained.reset();
          continue;
        }
        // An arbitrary iteration may need several predecessor visits to
        // exclude an unreachable state, even with the surviving invariants.
        if (!abstractInner.empty() && !inductInner) {
          stepInfo() << "Retrying with inner back-edge hypotheses at bound " << k << "\n";
          inductInner = true;
          initialQuery = true;
          retained.reset();
          continue;
        }
      }
      stepInfo() << "Inductive step k = " << k << (holds ? " holds" : " inconclusive") << "\n";
      if (!holds && rounds == 1 && query)
        state.inconclusiveStep = std::move(query);
      if (!holds)
        restore();
      return holds;
    }
  } catch (BaseFinished) {
    retained.reset();
    return false;
  } catch (const vereda::Unsupported &e) {
    unavailable = abstractInner.empty();
    retained.reset();
    stepInfo() << "Inductive step unavailable: " << e.what() << "\n";
    return false;
  }
}

static void reportProperties(vereda::checks::Checks &checks,
                             ArrayRef<vereda::solver::Status> status) {
  using vereda::solver::Status;
  results();
  std::string lastUnit;
  unsigned checked = 0, failed = 0;
  vereda::checks::number(checks);
  std::vector<size_t> order(checks.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
    return vereda::checks::before(checks[a], checks[b]);
  });
  // A copied cut remains independent for retirement and induction. Report
  // its source property once: any failure wins, otherwise every copy must
  // have been checked before the property can be reported as passed.
  std::map<std::string, std::vector<size_t>> copies;
  for (size_t i : order)
    if (checks[i].baseCandidate == SIZE_MAX)
      copies[checks[i].id()].push_back(i);
  std::set<std::string> reported;
  for (size_t i : order) {
    const vereda::checks::Check &c = checks[i];
    if (c.baseCandidate != SIZE_MAX || !reported.insert(c.id()).second)
      continue;
    bool fails = llvm::any_of(copies[c.id()], [&](size_t n) {
      return status[n] == Status::Fails;
    });
    if (!fails && llvm::any_of(copies[c.id()], [&](size_t n) {
          return status[n] == Status::NotChecked;
        }))
      continue;
    ++checked;
    failed += fails;
    std::string unit = c.loc.file + ", function " + llvm::demangle(c.loc.function);
    if (unit != lastUnit)
      outs() << (lastUnit.empty() ? "" : "\n") << unit << "\n";
    lastUnit = unit;
    outs() << "  ";
    WithColor(outs(), fails ? raw_ostream::RED : raw_ostream::GREEN, /*Bold=*/true)
        << (fails ? "FAILED" : "SUCCESS");
    outs() << (fails ? "       [" : "      [") << c.id() << "]  line " << c.loc.line << "  " << c.comment << "\n";
  }
  outs() << "\nProperties: " << checked << " checked, " << checked - failed
         << " passed, " << failed << " failed, " << copies.size() - checked
         << " not checked\n";
  outs() << "\n";
}

// A scalar summary cannot be reconstructed from its modular model. Look
// for a concrete witness in the shortest nonempty loop execution instead.
// This is a private, post-SAT query. Its failure never changes a verdict,
// and it may not end, so the verdict is printed before it.
static bool compactViolation(Function &fn, const vereda::checks::Check &goal,
                             function_ref<void(vereda::solver::Model &,
                                               const vereda::walker::Trace &,
                                               const vereda::checks::Checks &, size_t)> emit) {
  auto solver = vereda::solver::create(solverKind, true);
  if (!solver) {
    consumeError(solver.takeError());
    return false;
  }
  BMCState replay(std::move(*solver), fn);
  vereda::walker::Options opts;
  opts.unwind = 2; // One header visit to enter the body, one to take the exit.
  opts.unwindingAssertions = false;
  opts.forceMallocSuccess = forceMallocSuccess;
  opts.userAddresses = userAddresses;
  opts.property = Property::UnreachCall;
  opts.pointerCheck = ubPointerCheck;
  opts.vlaSizeCheck = vlaSizeCheck;
  opts.pragmaBounds = false;
  opts.assertions = !noAssertions;
  opts.showIterations = false;
  opts.summarise = false;
  opts.witness = true;
  std::string refusal;
  opts.incomplete = &refusal;
  if (auto err = vereda::walker::walk(fn, opts, *replay.encoder, *replay.memory,
                                      replay.checks, replay.trace)) {
    consumeError(std::move(err));
    return false;
  }
  if (!refusal.empty())
    return false;
  replay.observeOutputs();
  bool found = false;
  vereda::solver::decide(replay.terms, replay.checks, false, true,
      [&](const vereda::checks::Check &c, vereda::solver::Model &model) {
        if (c.property != goal.property || c.comment != goal.comment ||
            c.loc.file != goal.loc.file || c.loc.function != goal.loc.function ||
            c.loc.line != goal.loc.line || c.loc.col != goal.loc.col)
          return;
        model.assumeTrue(c.violated);
        emit(model, replay.trace, replay.checks, &c - replay.checks.data());
        found = true;
      });
  return found;
}

using vereda::walker::InputProbe;
enum class Trial { Confirmed, Inconclusive, UnusedProposal, Unsupported, Prefix, Complete };
static Trial tryInput(Function &fn, vereda::walker::ModuleCache &cache,
                      unsigned bound, InputProbe probe);

// Walks fn with the given bound, solves and prints the verdict; returns the
// exit code. Under --incremental-bmc, a failed unwinding or recursion
// assertion is not a verdict but BoundTooSmall, with unwindsAt set to its
// (checks.h); an unknown from the solver still ends the run, as in ESBMC.
// When releaseModule is non-null, the IR module is freed right after the walk,
// before solving, whenever no further walk or bound can run, to keep peak
// memory down.
// retained keeps a resumable prefix and its solver alive between bounds.
static int bmc(Function &fn, vereda::walker::ModuleCache &cache, unsigned bound,
               std::unique_ptr<Module> *releaseModule = nullptr,
               unsigned *unwindsAt = nullptr, std::unique_ptr<BMCState> *retained = nullptr,
               std::vector<const BasicBlock *> *finishedLoops = nullptr,
               const vereda::walker::Candidates *candidates = nullptr,
               std::vector<bool> *baseHolds = nullptr,
               function_ref<bool(unsigned)> addFalse = {}, bool *checkedCandidate = nullptr,
               bool *finiteBase = nullptr, std::optional<std::string> threadRefusal = {},
               bool betweenRetries = false, vereda::walker::InputProbe *inputProbe = nullptr,
               ArrayRef<const BasicBlock *> stepHeaders = {}, bool allowReductions = true) {
  const bool sequentialThreadPrefix = threadRefusal.has_value();
  auto prefixReason = [&](const std::string &stop) {
    if (stop.empty())
      return *threadRefusal;
    return *threadRefusal + "; sequential prefix stopped at " + stop;
  };
  // The prefix may itself fail before the walker records an incomplete cut.
  auto walkUnknown = [&](const Twine &reason) {
    if (!sequentialThreadPrefix)
      return unknown(reason);
    return unknown(Twine("incomplete: ") + prefixReason(reason.str()));
  };
  const bool threaded = !sequentialThreadPrefix &&
                        (deadlockCheck || vereda::ir::needsThreadModel(*fn.getParent()) ||
                         vereda::ir::needsMutexLedger(*fn.getParent()));
  if (finiteBase)
    *finiteBase = false;
  if (checkedCandidate)
    *checkedCandidate = false;
  if (finishedLoops)
    finishedLoops->clear();
  if (baseHolds)
    baseHolds->assign(candidates->list.size(), false);
  std::unique_ptr<BMCState> local;
  auto &state = retained ? *retained : local;
  bool checkUninit = ubUninitCheck && property == Property::All;
  if (!state || !state->resumable()) {
    Expected<camada::SMTSolverRef> created =
        vereda::solver::create(solverKind, incrementalSolver || incrementalBMC);
    if (!created) {
      errs() << "vereda: " << toString(created.takeError()) << "\n";
      return ErrorExit;
    }
    try {
      state = std::make_unique<BMCState>(std::move(*created), fn, checkUninit || threaded);
      if (candidates) {
        state->baseCandidates.list = candidates->list;
        state->baseCandidates.properties = candidates->properties;
        state->baseCandidates.observeBaseHeaders = candidates->observeBaseHeaders;
      }
    } catch (const vereda::Unsupported &e) {
      if (inputProbe)
        return BoundTooSmall;
      return walkUnknown(Twine("unsupported: ") + e.what());
    }
  }
  camada::SMTSolver &solver = *state->solver;
  // Later solving phases need fresh instances to discard earlier properties.
  // The first phase keeps marked walk-query state unless --fresh-solver asks
  // to discard it (#452). Across incremental-BMC bounds, renewing is opt-in.
  bool renewBeforeSolve = !incrementalSolver && (!incrementalBMC || freshSolver);
  progress((state->resumable() ? "Resuming " : "Walking ") + entry);
  if (std::getenv("VEREDA_TRACE_QUERIES")) {
    info() << "Base walk bound = " << bound << "\n";
    outs().flush();
  }
  vereda::util::Stopwatch walkTime;
  auto &terms = state->terms;
  auto &checks = state->checks;
  auto &trace = state->trace;
  unsigned symbols = 0;
  size_t objects = 0, historicalObjects = 0;
  // Peak memory after the walk covers the walker and the terms it built;
  // the growth during solving is the solver's search. Printed also for a
  // walk that fails, so its time shows in the log.
  auto walked = [&] {
    info() << "Walk time: " << walkTime.elapsed() << " (" << checks.size()
           << (checks.size() == 1 ? " check, " : " checks, ") << symbols
           << " symbols, " << objects << " objects, " << historicalObjects
           << " historical objects, peak memory " << vereda::util::peakMemory() << ")\n";
  };
  auto beforeSpawn = [&](std::string refusal) {
    info() << "Thread encoding unavailable: " << refusal
           << "; checking sequential prefixes before spawn\n";
    // Failed construction can leave unconstrained shared reads. A partial
    // schedule can exclude valid paths. Rebuild from scratch in either case.
    state.reset();
    incomplete.clear();
    return bmc(fn, cache, bound, releaseModule, unwindsAt, nullptr, finishedLoops,
               candidates, baseHolds, addFalse, checkedCandidate, finiteBase,
               std::move(refusal), betweenRetries, nullptr, stepHeaders);
  };
  {
    auto &enc = *state->encoder;
    auto &memory = *state->memory;
    vereda::walker::Options walkOpts{bound,
                                     !noUnwindingAssertions || incrementalBMC,
                                     forceMallocSuccess,
                                     property,
                                     !incrementalBMC,
                                     !noSummarizeArrayLoops,
                                     // Waypoints serve violation witnesses only.
                                     !witnessFile.empty() && violationWitnesses(),
                                     ubPointerCheck,
                                     vlaSizeCheck,
                                     !noAssertions,
                                     multiProperty,
                                     checkUninit,
                                     boundedUnrollLimit(bound),
                                     loopBounds};
    walkOpts.userAddresses = userAddresses;
    if (allowReductions && candidates && incrementalBMC && !multiProperty && !threaded &&
        !inputProbe && !sequentialThreadPrefix && !dumpSMTOnly && !dumpSMTToo &&
        property == Property::UnreachCall && !kInductionParallel)
      walkOpts.boundedReduction = &state->boundedReduction;
    walkOpts.moduleCache = &cache;
    walkOpts.refuseCallbacks = refuseCallbacks;
    walkOpts.foldedTermBudget = foldedTermBudget;
    walkOpts.inputProbe = inputProbe;
    if (!inputProbe && !threaded && !sequentialThreadPrefix && incrementalBMC &&
        !multiProperty && !dumpSMTOnly && !dumpSMTToo &&
        (property == Property::ValidMemCleanup || property == Property::ValidMemSafety))
      walkOpts.cleanupInputs = &state->cleanupInputs;
    if (inputProbe)
      walkOpts.summarise = false;
    state->checkedLassoCandidates.clear();
    state->checkedLassoIncomplete = false;
    if (property == Property::Termination && fn.hasFnAttribute("vereda.recurrent.checked")) {
      walkOpts.checkedLassoCandidates = &state->checkedLassoCandidates;
      walkOpts.checkedLassoIncomplete = &state->checkedLassoIncomplete;
    }
    walkOpts.memoryLeakCheck = memoryLeakCheck;
    walkOpts.unlimitedScanfCheck = unlimitedScanfCheck;
    walkOpts.noReachableMemoryLeak = noReachableMemoryLeak;
    walkOpts.pragmaBounds = !incrementalBMC;
    if (incrementalBMC)
      walkOpts.nextBound = nextDoublingBound;
    if (candidates)
      walkOpts.candidates = &state->baseCandidates;
    if (finishedLoops)
      walkOpts.finishedLoops = &state->finishedLoops;
    if (candidates && witnessInfo && property == Property::UnreachCall)
      walkOpts.reachedHeaders = &state->reachedHeaders;
    walkOpts.incomplete = &incomplete;
    walkOpts.deadlockCheck = deadlockCheck;
    walkOpts.dataRaceCheck = property == Property::NoDataRace || (property == Property::All && ubDataRaceCheck);
    walkOpts.allSchedules = &state->allSchedules;
    if (threaded && !candidates && !inputProbe && !multiProperty && !deadlockCheck &&
        !dumpSMTOnly && !dumpSMTToo &&
        (property == Property::NoDataRace || property == Property::NoOverflow ||
         property == Property::UnreachCall))
      walkOpts.partialSchedule = &state->partialSchedule;
    walkOpts.sequentialThreadPrefix = sequentialThreadPrefix;
    // A cut is not a program violation. Incremental BMC still uses unwinding
    // checks to request another bound; explicit bounded prefix walks assume it.
    if (sequentialThreadPrefix && !incrementalBMC)
      walkOpts.unwindingAssertions = false;
    if (retained && walkOpts.reachedHeaders)
      walkOpts.witnessRanges = &state->witnessRanges;
    if (retained && !state->walk)
      state->walk = std::make_unique<vereda::walker::Incremental>(fn, walkOpts, enc, memory,
                                                               checks, trace);
    state->allSchedules = false;
    Error e = state->walk ? state->walk->advance(bound)
                          : vereda::walker::walk(fn, walkOpts, enc, memory, checks, trace);
    symbols = enc.symbolCount();
    objects = memory.objectCount();
    historicalObjects = memory.historyCount();
    if (state->boundedReduction) {
      // An arbitrary prefix can only prove safety. Never use it to report
      // violations, discharge candidates or resume at a larger bound.
      if (!e && incomplete.empty()) {
        state->observeOutputs();
        auto result = vereda::solver::decide(terms, checks, false, true,
                                             [](const auto &, auto &) {});
        if (!result.deferred && result.kind == vereda::solver::Verdict::Safe) {
          walked();
          workers.claim();
          info() << "Proved by bounded reduction at bound " << bound << "\n";
          return finish(successful());
        }
      }
      consumeError(std::move(e));
      state.reset();
      incomplete.clear();
      return bmc(fn, cache, bound, releaseModule, unwindsAt, retained, finishedLoops,
                 candidates, baseHolds, addFalse, checkedCandidate, finiteBase,
                 threadRefusal, betweenRetries, inputProbe, stepHeaders, false);
    }
    if (e) {
      walked();
      if (inputProbe) {
        consumeError(std::move(e));
        return BoundTooSmall;
      }
      if (threaded && property != Property::Termination)
        return beforeSpawn(toString(std::move(e)));
      return finish(walkUnknown(toString(std::move(e))));
    }
  }
  if (sequentialThreadPrefix)
    incomplete = prefixReason(incomplete);
  state->observeOutputs();
  if (!state->resumable()) {
    state->walk.reset();
    state->encoder.reset();
    state->memory.reset();
  }
  walked();
  outs().flush(); // solving may run until a timeout kills the process

  if (dumpSMTOnly || dumpSMTToo) {
    // The checks are assumptions in decide(); here their disjunction is
    // asserted, in a scope of its own, so the script stands alone.
    vereda::encode::Term anyViolated = terms.boolean(false);
    for (const vereda::checks::Check &c : checks)
      if (c.baseCandidate == SIZE_MAX)
        anyViolated = terms.lor(anyViolated, c.violated);
    auto formula = terms.dumpExact(anyViolated, /*inductionStep=*/false);
    std::string name = incrementalBMC ? "formula-k" + std::to_string(bound) + ".smt2" : "formula.smt2";
    if (!dump(name, [&](raw_ostream &os) {
          if (incrementalBMC)
            os << "; bound " << bound << "\n";
          os << formula;
        }))
      return finish(ErrorExit);
    if (dumpSMTOnly) {
      // Without solving, incremental BMC goes on to the next bound until the
      // walk finishes every loop, which leaves no unwinding check open. It
      // skips only the bounds every open loop's known trip count rules out.
      if (!incomplete.empty())
        return finish(successful());
      unsigned least = 0;
      bool open = false;
      for (const vereda::checks::Check &c : checks)
        if (c.isUnwinding() && !terms.isFalse(c.violated)) {
          if (!c.boundCut)
            return finish(walkUnknown(c.comment));
          least = open ? std::min(least, c.unwindsAt) : c.unwindsAt;
          open = true;
        }
      if (!incrementalBMC || !open)
        return finish(0);
      *unwindsAt = least;
      return BoundTooSmall;
    }
  }

  // Record what a single input partition proved. Neither an incomplete
  // walk nor an unproved assertion can certify coverage. An open bound
  // cut at most allows the base to advance.
  auto *partition = inputProbe ? std::get_if<InputProbe::Leak>(&inputProbe->policy) : nullptr;
  auto cover = [&](auto holds) {
    if (!partition || !partition->consumed || !incomplete.empty())
      return;
    bool open = false;
    for (size_t i = 0; i < checks.size(); ++i) {
      if (holds(i))
        continue;
      if (!checks[i].isUnwinding() || !checks[i].boundCut)
        return;
      open = true;
    }
    partition->coverage = open ? InputProbe::Leak::Prefix : InputProbe::Leak::Complete;
  };
  if (inputProbe && !llvm::any_of(checks, [&](const auto &c) {
        return !c.isUnwinding() && !terms.isFalse(c.violated);
      })) {
    cover([&](size_t i) { return terms.isFalse(checks[i].violated); });
    return BoundTooSmall;
  }
  if (inputProbe) {
    if (auto *proposal = std::get_if<InputProbe::Proposal>(&inputProbe->policy)) {
      SmallString<32> text;
      if (proposal->sites)
        text = "vector";
      else
        proposal->value.toString(text);
      info() << "Candidate input " << text << " may reach the error; checking it\n";
    }
  }

  // A join can turn known heap links into symbolic array reads. Replay
  // the scalar alternatives only when such reads affect a leak check.
  // A fixed object can still have a symbolic lifetime. Reading its flag
  // by constant ID does not require resolving a symbolic pointer.
  // Keep the original solver untouched. No individual replay proves safety.
  using Budget = vereda::encode::Terms::Budget;
  auto budget = property == Property::ValidMemSafety ? Budget::NoDataReads : Budget::NoReads;
  auto readsMemory = [&](const auto &check) {
    return check.property == vereda::checks::Property::MemoryLeak &&
           !terms.within(check.violated, UINT_MAX, budget);
  };
  if (partition && (!partition->consumed || llvm::any_of(checks, readsMemory)))
    return BoundTooSmall;
  if (!state->cleanupInputs.values.empty() && llvm::any_of(checks, readsMemory)) {
    auto values = std::exchange(state->cleanupInputs.values, {});
    auto replay = [&](InputProbe::Leak part) {
      // A rejected private walk can encounter an incomplete operation
      // which the ordinary walk proves unreachable.
      auto saved = incomplete;
      auto restore = scope_exit([&] { incomplete = std::move(saved); });
      return tryInput(fn, cache, bound, {part});
    };
    std::map<CallInst *, std::map<uint64_t, ConstantInt *>> covered;
    for (auto &value : values) {
      info() << (property == Property::ValidMemSafety
                     ? "Replaying memtrack input "
                     : "Replaying cleanup input ")
             << value.second->getZExtValue() << "\n";
      Trial trial = replay({value});
      if (trial == Trial::Confirmed)
        return 1;
      if (trial == Trial::Complete)
        covered[value.first][value.second->getZExtValue()] = value.second;
    }
    // A heap merge has already supplied these distinct alternatives. When
    // complete proofs cover an interval, check its complement in one walk.
    // Never mix values of different calls or fill gaps between alternatives.
    // No private candidate evidence is carried into induction.
    for (auto *site : state->cleanupInputs.sites) {
      const auto &cases = covered[site];
      if (cases.size() < 2 || !incomplete.empty())
        continue;
      auto [lo, first] = *cases.begin();
      auto [hi, last] = *cases.rbegin();
      if (hi - lo != cases.size() - 1)
        continue;
      info() << "Checking remaining inputs outside [" << lo << ", " << hi << "]\n";
      Trial trial = replay({{site, first}, last});
      if (trial == Trial::Confirmed)
        return 1;
      if (trial == Trial::Complete) {
        workers.claim();
        info() << "Proved by exhaustive input partitions at bound " << bound << "\n";
        return finish(successful());
      }
      if (trial == Trial::Prefix) {
        info() << "Covered input partitions at bound " << bound << "\n";
        *unwindsAt = 0;
        return BoundTooSmall;
      }
      break;
    }
  }
  const bool useIncremental = incrementalSolver || (state->resumable() && !renewBeforeSolve);
  bool assumeSiblings = false;
  // Even a final walk can reuse solver work between sibling claims. Check
  // for siblings alongside merged claims before releasing the term graph.
  // A retained walk query already has its own first-claim probe.
  if (!useIncremental && !renewBeforeSolve && !multiProperty &&
      !terms.hasPreservedQueryState() && solverKind == camada::SolverKind::Bitwuzla) {
    SmallVector<vereda::encode::Term, 16> claims;
    for (const auto &c : checks)
      if (c.baseCandidate == SIZE_MAX && !c.isUnwinding() && !terms.isFalse(c.violated))
        claims.push_back(c.violated);
    assumeSiblings = terms.siblingsWithAlternatives(claims);
  }

  // Witness replay substitutes concrete indices in summarised trace terms.
  // Their expression graphs must outlive the walk until replay finishes.
  if (!state->resumable() && trace.summaryRanges().empty())
    terms.releaseWalkTables();

  auto isAssertion = [](const vereda::checks::Check &c) {
    return !c.isUnwinding();
  };
  bool hasNonConstAssert = false, hasNonConstUnwind = false, hasOpenUnwind = false;
  // The thread proof below reads the IR after solving, so a run that may try
  // it keeps the module. It also covers the sequential prefix walk that
  // replaces an unavailable thread encoding.
  const bool threadProof = vereda::ir::needsThreadModel(*fn.getParent()) && incrementalBMC &&
                           bound == 1 && property == Property::UnreachCall && !deadlockCheck &&
                           !multiProperty && !dumpSMTToo && invariantMarkers.empty();
  for (const vereda::checks::Check &c : checks) {
    if (c.baseCandidate != SIZE_MAX || terms.isFalse(c.violated))
      continue;
    if (isAssertion(c)) {
      hasNonConstAssert = true;
    } else {
      hasOpenUnwind = true;
      if (!(incrementalBMC && terms.isTrue(c.violated)))
        hasNonConstUnwind = true;
    }
  }
  if (!state->partialSchedule.empty()) {
    if (!hasNonConstAssert)
      return beforeSpawn("unsupported: " + state->partialSchedule);
    info() << "Checking admitted thread prefixes only: " << state->partialSchedule << "\n";
  }
  // These are certificates for the cuts exposed by this prefix, not a bound
  // on code beyond them. A prefix advanced between retries has already
  // checked its safety goals by the time a shallower step reuses it. On
  // BoundTooSmall those goals passed, even if they needed the solver.
  // Let finite cuts defer repeat steps within that prefix. Reconsider at
  // the next fresh bound, where new safety checks may need induction.
  if (finiteBase && (property == Property::NoOverflow || property == Property::UnreachCall) &&
      hasOpenUnwind && (!hasNonConstAssert || betweenRetries)) {
    *finiteBase = llvm::all_of(checks, [&](const auto &c) {
      return c.baseCandidate != SIZE_MAX || !c.isUnwinding() || terms.isFalse(c.violated) ||
             c.unwindsAt > bound;
    });
  }
  bool solverUsed = false;
  // The original walk uses modular arithmetic after dropping poison flags.
  // Its repeated-state query over-approximates every checked lasso. UNSAT
  // therefore rules out any contribution from the auxiliary graph at this
  // bound. SAT (or an inconclusive query) requests the independent proof.
  auto requestChecked = [&] {
    // A missed diagnostic header cannot justify excluding the checked graph.
    // A feasible earlier candidate remains a request at every later bound.
    if (state->checkedLassoRequested || state->checkedLassoIncomplete) {
      state->checkedLassoRequested = true;
      if (checkedCandidate)
        *checkedCandidate = true;
      return true;
    }
    auto candidate = terms.boolean(false);
    for (auto repeats : state->checkedLassoCandidates)
      candidate = terms.lor(candidate, repeats);
    if (!terms.isFalse(candidate) && solverUsed) {
      terms.renew();
      solverUsed = false;
    }
    bool requested = false;
    if (!terms.isFalse(candidate)) {
      bool usedChain = terms.hasDeferredFreeOrder();
      auto res = vereda::encode::checked(
          solver, solver.checkSatAssuming(terms.withChainOrder({terms.solverTerm(candidate)})));
      if (res == camada::CheckResult::UNSAT && usedChain && terms.hasDeferredFreeOrder()) {
        terms.releaseChainOrder();
        res = vereda::encode::checked(solver,
            solver.checkSatAssuming({terms.solverTerm(candidate)}));
      }
      requested = res != camada::CheckResult::UNSAT;
    }
    state->checkedLassoRequested = requested;
    if (checkedCandidate)
      *checkedCandidate = requested;
    return requested;
  };

  // With no pending program checks, a known finite loop bound lets us
  // extend the walk instead of solving just to decide whether to extend it.
  // Only defer within the next doubled bound, and keep the last configured
  // bound: its query may prove the cut unreachable.
  if (incrementalBMC && incomplete.empty() && !hasNonConstAssert &&
      hasNonConstUnwind && !multiProperty) {
    unsigned least = UINT_MAX;
    bool bounded = true;
    for (const vereda::checks::Check &c : checks) {
      if (!c.isUnwinding() || terms.isFalse(c.violated))
        continue;
      if (!c.boundCut || c.unwindsAt <= bound) {
        bounded = false;
        break;
      }
      least = std::min(least, c.unwindsAt);
    }
    uint64_t next = uint64_t(bound) +
                    ((uint64_t(least) - bound + kStep - 1) / kStep) * kStep;
    if (bounded && least <= 2 * uint64_t(bound) &&
        (unlimitedKSteps || next <= maxKStep)) {
      info() << "Deferring unwinding-only solve until bound " << least << "\n";
      *unwindsAt = least;
      if (checkedCandidate)
        requestChecked();
      return BoundTooSmall;
    }
  }
  // An unreplayed scalar loop blocks a violation sequence even without
  // array ranges. Compact replay starts a fresh walk and needs no such ranges.
  const bool scalarBarrier = witnessInfo && violationWitnesses() &&
      llvm::any_of(trace, [](const auto &step) {
        return step.kind == vereda::walker::Step::ScalarSummary;
      });
  const bool mayReplay = scalarBarrier && property == Property::UnreachCall &&
      !threaded && !sequentialThreadPrefix && !multiProperty && incrementalBMC &&
      loopBounds.empty();
  // Only release the IR when neither another bound nor a witness replay
  // can require another walk.
  if (!state->resumable()) {
    trace.releaseInternTables();
    if (releaseModule && !mayReplay && state->partialSchedule.empty() &&
        (!incrementalBMC || !hasOpenUnwind) && !(threadProof && !incomplete.empty())) {
      cache.clear();
      releaseModule->reset();
    }
  }

  progress("Solving with " + solver.getSolverNameAndVersion());
  vereda::util::Stopwatch solveTime;
  using vereda::solver::Status;
  // The time so far goes before each error trace, which is not solving
  // time, and after solving when there is no trace.
  bool traced = false, witnessWritten = false;
  // The search for a concrete witness, run once the verdict is out.
  std::function<void()> replayWitness;
  auto solvingTime = [&] {
    std::string msg;
    raw_string_ostream(msg) << "Solving time: " << solveTime.elapsed() << " (peak memory "
                            << vereda::util::peakMemory() << ")";
    info() << msg << "\n";
    outs().flush();
  };
  auto onViolated = [&](const vereda::checks::Check &c, vereda::solver::Model &model) {
    size_t idx = &c - checks.data();
    // Under --incremental-bmc an unwound loop asks for a larger bound;
    // it is not a bug to show.
    if ((incrementalBMC || threaded) && c.isUnwinding())
      return;
    workers.claim();
    solvingTime();
    traced = true;
    progress("Building error trace");
    // One reader per solver answer, shared by every check it violates and by
    // the witness, so no value is asked of the solver twice.
    model.assumeTrue(c.violated);
    auto emit = [&](vereda::solver::Model &model, const vereda::walker::Trace &trace,
                    const vereda::checks::Checks &checks, size_t idx) {
      const vereda::checks::Check &c = checks[idx];
      vereda::witness::printCounterexample(model, trace, checks, idx, outs(),
                                           showLibraryStates);
      if (c.property == vereda::checks::Property::NonTermination && witnessInfo)
        errs() << "vereda: no witness: non-termination needs a lasso witness\n";
      else if (witnessInfo && !violationWitnesses() && !c.isUnwinding())
        errs() << "vereda: no witness: a violation witness needs a call to reach_error as its target\n";
      if (witnessInfo && violationWitnesses() && !witnessWritten &&
          c.property != vereda::checks::Property::NonTermination) {
        outs().flush(); // the file may be standard output too
        Error err = vereda::witness::violationWitness(
            model, trace, checks, idx, *witnessInfo, entry,
            [&](function_ref<void(raw_ostream &)> write) {
              witnessWritten = true;
              std::error_code ec;
              raw_fd_ostream os(witnessFile, ec);
              if (ec)
                errs() << "vereda: cannot write " << witnessFile << ": " << ec.message() << "\n";
              else
                write(os);
            }, specification().value_or(vereda::witness::Specification::UnreachCall));
        if (err)
          errs() << "vereda: no witness: " << toString(std::move(err)) << "\n";
      }
    };
    if (scalarBarrier && !witnessWritten) {
      // Stop at the first possible target, even inside a symbolic range.
      for (const auto &step : trace) {
        if (step.kind == vereda::walker::Step::Check && step.check == idx)
          break;
        if (step.kind != vereda::walker::Step::ScalarSummary)
          continue;
        // Match violationWitness, which also refuses an unknown guard.
        if (auto *entered = model.value(step.guard); entered && entered->isZero())
          continue;
        // The model does not outlive this call, so keep the trace as text.
        std::string text;
        raw_string_ostream os(text);
        vereda::witness::printCounterexample(model, trace, checks, idx, os, showLibraryStates);
        auto refuse = [text = std::move(text), at = trace.loc(step).display()] {
          outs() << text;
          errs() << "vereda: no witness: cannot write a violation witness across an unreplayed "
                    "scalar loop summary at " << at << "\n";
        };
        if (!mayReplay) {
          refuse();
          return;
        }
        replayWitness = [&fn, goal = c, emit, refuse = std::move(refuse)] {
          outs().flush();
          try {
            if (compactViolation(fn, goal, emit))
              return;
          } catch (const vereda::Unsupported &) {
            // Retain the original trace and the scalar witness refusal.
          }
          refuse();
        };
        return;
      }
    }
    emit(model, trace, checks, idx);
  };
  auto selectViolation = [&](size_t solved, vereda::solver::Model &model) {
    return vereda::witness::firstViolation(model, trace, checks, solved);
  };
  if (renewBeforeSolve)
    terms.renew(/*force=*/freshSolver);
  auto decideBase = [&] {
    using vereda::solver::BoxResult;
    using vereda::solver::Verdict;
    state->boxedBaseProof = false;
    // Boxes first, without branching, which can take exponentially many.
    auto byBoxes = [&](bool branch) -> std::optional<Verdict> {
      if (multiProperty || !terms.hasFloatOperations())
        return {};
      // Before the scope, as in the step below.
      if (branch)
        terms.hasDeferredFreeOrder();
      state->solver->push();
      auto restore = scope_exit([&] { state->solver->pop(); });
      if (branch)
        terms.constrainDivisions();
      // Program claims first, then the cuts.
      SmallVector<const vereda::checks::Check *> claims;
      for (bool cut : {false, true})
        for (const auto &c : checks)
          if (c.isUnwinding() == cut && (cut || c.baseCandidate == SIZE_MAX))
            claims.push_back(&c);
      // At the point the solver has only the rest of the run to find, and its
      // model is the counterexample. A cut needs none.
      const vereda::checks::Check *failed = nullptr;
      auto confirm = [&](size_t i) -> std::optional<bool> {
        if (claims[i]->isUnwinding())
          return {};
        if (vereda::encode::checked(*state->solver, state->solver->checkSatAssuming(
                terms.withChainOrder({terms.solverTerm(claims[i]->violated)}))) !=
            camada::CheckResult::SAT)
          return false;
        vereda::solver::Model model(*state->solver, terms);
        model.assumeTrue(claims[i]->violated);
        failed = &checks[selectViolation(claims[i] - checks.data(), model)];
        onViolated(*failed, model);
        return true;
      };
      auto boxes = branch ? tryBoxes(terms, claims, branch, info, confirm)
                          : tryBoxes(terms, claims, branch, info);
      Verdict result;
      result.status.assign(checks.size(), Status::NotChecked);
      for (const auto *c : ArrayRef(claims).take_front(boxes.claim)) {
        size_t i = c - checks.data();
        checks[i].violated = terms.boolean(false);
        result.status[i] = Status::Holds;
      }
      if (boxes.kind == BoxResult::Refuted) {
        state->boxedBaseProof = true;
        return result;
      }
      if (failed) {
        result.kind = Verdict::Violated;
        result.check = failed;
        result.status[failed - checks.data()] = Status::Fails;
        return result;
      }
      // A cut that seems open only asks for a larger bound, so it needs no
      // solver query.
      const auto *c = claims[boxes.claim];
      if (boxes.kind != BoxResult::Reached || !c->boundCut || !incrementalBMC || !incomplete.empty())
        return {};
      state->boxedBaseProof = true;
      result.kind = Verdict::Violated;
      result.check = c;
      result.status[c - checks.data()] = Status::Fails;
      return result;
    };
    if (auto result = byBoxes(/*branch=*/false))
      return std::move(*result);
    if (auto result = byBoxes(/*branch=*/true))
      return std::move(*result);
    if (useIncremental || assumeSiblings) {
      // Splitting sibling claims alone must not start a parallel search.
      bool parallelWitness = useIncremental && !kInductionParallel &&
                             solverKind == camada::SolverKind::Bitwuzla;
      return vereda::solver::decide(terms, checks, multiProperty, incrementalBMC, onViolated,
                                    selectViolation, parallelWitness);
    }
    return vereda::solver::decideNonIncremental(terms, checks, multiProperty, incrementalBMC,
                                                onViolated, solverUsed, selectViolation);
  };
  auto verdict = decideBase();
  // A deferred verdict may only advance the bound. Where it would end the
  // run or prove a base case, discharge its pending proofs before using it.
  if (verdict.deferred && verdict.kind == vereda::solver::Verdict::Violated &&
      (exactBase || kInductionParallel || !incomplete.empty())) {
    if (solverUsed) {
      terms.renew();
      solverUsed = false;
    }
    if (!vereda::solver::dischargeDeferred(terms, checks, verdict)) {
      terms.releaseChainOrder();
      verdict = decideBase();
    }
  }
  if (inputProbe && (verdict.kind != vereda::solver::Verdict::Violated ||
                     verdict.check->isUnwinding())) {
    if (!verdict.deferred && verdict.kind != vereda::solver::Verdict::Unknown)
      cover([&](size_t i) { return verdict.status[i] == Status::Holds; });
    return BoundTooSmall;
  }
  // A forked counterexample prints its own solving time in onViolated.
  if (!traced && !(verdict.kind == vereda::solver::Verdict::Violated &&
                   !verdict.check->isUnwinding()))
    solvingTime();

  // An admitted counterexample survives. A proof, a cut or an inconclusive
  // answer on a restricted ledger cannot replace the independent prefix.
  if (!state->partialSchedule.empty()) {
    if (verdict.kind != vereda::solver::Verdict::Violated || verdict.check->isUnwinding())
      return beforeSpawn("unsupported: " + state->partialSchedule);
    // Do not print successes for sibling claims on a subset of schedules.
    std::replace(verdict.status.begin(), verdict.status.end(), Status::Holds, Status::NotChecked);
  }
  if (verdict.kind == vereda::solver::Verdict::Unknown) {
    if (addFalse && requestChecked() && addFalse(bound))
      return finish(1);
    return finish(walkUnknown(verdict.detail));
  }

  // An absent or unchecked obligation is not evidence that a loop finished.
  // Use the base solver's report, including every merged claim for a header.
  if (finishedLoops) {
    std::map<const BasicBlock *, bool> discharged;
    for (const auto *header : state->finishedLoops)
      discharged.emplace(header, true);
    for (size_t i = 0; i < checks.size(); ++i) {
      if (const auto *header = static_cast<const BasicBlock *>(checks[i].loopHeader)) {
        auto [it, inserted] = discharged.emplace(header, true);
        it->second &= verdict.status[i] == Status::Holds;
      }
    }
    // Only a separate step can retire. A nested loop may finish in this
    // prefix, but its candidates are checked by the enclosing transition.
    // Solving them here cannot supply evidence to any retired step.
    // A call past an open recursion cut may enter any loop again.
    bool recursionOpen = false;
    for (size_t i = 0; i < checks.size(); ++i)
      recursionOpen |= checks[i].isUnwinding() && !checks[i].loopHeader &&
                       verdict.status[i] != Status::Holds;
    if (!recursionOpen)
      for (const auto *header : stepHeaders)
        if (auto it = discharged.find(header); it != discharged.end() && it->second)
          finishedLoops->push_back(header);
  }

  bool bug = false;
  for (size_t i = 0; i < checks.size(); ++i)
    bug |= verdict.status[i] == Status::Fails && isAssertion(checks[i]);
  // A concrete failure ends the base case. No induction step can
  // consume further evidence about completed loops in this case.
  // Otherwise, solve candidate obligations only for completed loops.
  // Candidate failures do not affect the program verdict. These
  // claims share the walk's checkpoint/rollback machinery, including all
  // header visits and the final exit visit. Absence supplies no evidence.
  // A complete base proof needs no inductive candidate evidence. Solving
  // those auxiliary obligations can materialize large heap layouts even
  // when every program check and unwinding obligation already folded.
  if (!bug && hasOpenUnwind && baseHolds && !finishedLoops->empty()) {
    vereda::checks::Checks obligations;
    for (const auto &c : checks)
      if (c.baseCandidate != SIZE_MAX &&
          llvm::is_contained(*finishedLoops, candidates->list[c.baseCandidate].header)) {
        obligations.push_back(c);
        obligations.back().baseCandidate = SIZE_MAX;
      }
    if (!obligations.empty()) {
      if (solverUsed) {
        terms.renew();
        solverUsed = false;
      }
      auto checked = vereda::solver::decide(terms, obligations, true, false,
          [](const auto &, auto &) {});
      size_t n = 0;
      for (const auto &c : checks)
        if (c.baseCandidate != SIZE_MAX &&
            llvm::is_contained(*finishedLoops, candidates->list[c.baseCandidate].header))
          (*baseHolds)[c.baseCandidate] = checked.status[n++] == Status::Holds;
    }
  }

  // Try the independent inductive proof once, after the finite SC walk
  // (including no-trace summaries) leaves an open loop obligation or stops
  // at a step it cannot encode. The proof does not use the walk.
  if (!bug && threadProof &&
      (!incomplete.empty() || (hasOpenUnwind && verdict.check && verdict.check->loopHeader)) &&
      vereda::analysis::threadInvariant(fn)) {
    workers.claim();
    info() << "Thread invariant excludes all error calls\n";
    incomplete.clear();
    return finish(successful());
  }
  // Admission failures describe unsupported executions, not missing loop
  // iterations. Keep real counterexamples, but never deepen these failures.
  if (!bug)
    for (size_t i = 0; i < checks.size(); ++i)
      if (verdict.status[i] == Status::Fails && checks[i].isUnwinding() &&
          !checks[i].boundCut) {
        workers.claim();
        return finish(walkUnknown(checks[i].comment));
      }
  if (!bug && !incomplete.empty()) {
    workers.claim();
    reportProperties(checks, verdict.status);
    return finish(successful());
  }
  if (incrementalBMC && verdict.check && verdict.check->boundCut && !bug) {
    const auto &c = *verdict.check;
    info() << "Bound " << bound << " too small: " << c.comment
           << " function " << c.loc.function;
    if (c.loc.line)
      outs() << " line " << c.loc.line;
    outs() << "\n";
    outs().flush();
    // Thread ledgers are rebuilt, so avoid rebuilding every intervening
    // depth when the cut has no known finite trip count. Skipping bounds
    // changes search order only; every visited bound retains all obligations.
    *unwindsAt = threaded ? std::max(verdict.check->unwindsAt, nextDoublingBound(bound))
                         : verdict.check->unwindsAt;
    if (checkedCandidate)
      requestChecked();
    if (verdict.deferred)
      deferredBound = std::max(deferredBound, bound);
    else if (bound >= deferredBound)
      deferredBound = 0;
    // Only a plain base walk can carry this proof forward. Publishing a
    // delayed layout adds constraints, but releasing a speculative chain
    // order can admit new models. Keep dumps and all-property runs complete.
    if (state->resumable() && !candidates && !threaded && !multiProperty && !dumpSMTToo &&
        !verdict.deferred && !terms.chainOrder())
      for (size_t i = 0; i < checks.size(); ++i)
        if (verdict.status[i] == Status::Holds)
          state->walk->dischargeProgramCheck(i);
    // The solver holds the last phase's query; a resumed walk needs it without.
    if (solverUsed) {
      if (state->resumable())
        terms.renew();
      else
        state.reset();
    }
    return BoundTooSmall;
  }

  // A complete schedule encoding proves safety only for its ledger. Require
  // positive evidence for every admission and bound check, even when no
  // failing check was selected. Reachable incremental cuts deepened above.
  if (threaded && !bug) {
    if (!state->allSchedules)
      return finish(unknown("incomplete thread schedule coverage"));
    for (size_t i = 0; i < checks.size(); ++i)
      if (checks[i].isUnwinding() && verdict.status[i] != Status::Holds)
        return finish(unknown("incomplete finite thread-program coverage"));
  }

  if (!incrementalBMC && verdict.check &&
      verdict.check->property != vereda::checks::Property::NonTermination &&
      addFalse && requestChecked() && addFalse(bound))
    return finish(1);

  workers.claim(bug || incomplete.empty());
  reportProperties(checks, verdict.status);
  if (verdict.check) {
    WithColor(outs(), raw_ostream::RED, /*Bold=*/true) << "VERIFICATION FAILED";
    outs() << "\n";
    // A failed unwinding assertion is no violation of the property, nor any
    // failure of termination, which shows no non-termination.
    auto deref = [&] {
      vereda::checks::Property p = verdict.check->property;
      return p == vereda::checks::Property::NullDereference ||
             p == vereda::checks::Property::CodeDereference ||
             p == vereda::checks::Property::InvalidPointer ||
             p == vereda::checks::Property::UseAfterFree ||
             p == vereda::checks::Property::InvalidPointer ||
             p == vereda::checks::Property::MemcpyBounds ||
             p == vereda::checks::Property::MemsetBounds ||
             p == vereda::checks::Property::MemcmpBounds ||
             p == vereda::checks::Property::ArrayBounds ||
             p == vereda::checks::Property::HeapArrayBounds ||
             p == vereda::checks::Property::ObjectBounds ||
             p == vereda::checks::Property::HeapObjectBounds ||
             p == vereda::checks::Property::ExpiredPointer;
    };
    svcomp(verdict.check->property == vereda::checks::Property::NonTermination ? "FALSE_TERMINATION"
           : !bug || property == Property::Termination ? "UNKNOWN"
           : property == Property::NoDataRace ? "FALSE_DATARACE"
           : property == Property::UnreachCall ? "FALSE_REACH"
           : property == Property::ValidMemCleanup ? "FALSE_MEMCLEANUP"
           : verdict.check->property == vereda::checks::Property::MemoryLeak ? "FALSE_MEMTRACK"
           : property == Property::ValidFree ||
                   (property == Property::ValidMemSafety && !deref()) ? "FALSE_FREE"
           : property == Property::ValidMemSafety ? "FALSE_DEREF"
                                                  : "FALSE_OVERFLOW");
    if (replayWitness)
      replayWitness();
    return finish(1);
  }
  if (kInduction)
    info() << "Proved by base case (complete unwinding) at bound " << bound << "\n";
  return finish(successful());
}

// The cursor and solver belong to this trial alone. A confirmed failure
// stands on its own. A proof applies only to the selected input partition.
static Trial tryInput(Function &fn, vereda::walker::ModuleCache &cache,
                      unsigned bound, InputProbe probe) {
  auto *proposal = std::get_if<InputProbe::Proposal>(&probe.policy);
  // Leak trials fold finite prefixes like the base. A closure follows its
  // proposed route. Only unlimited floating proposals may fold concrete prefixes.
  bool fold = proposal ? incrementalBMC && unlimitedKSteps
                       : !std::holds_alternative<InputProbe::Closure>(probe.policy);
  std::unique_ptr<BMCState> prefix;
  unsigned ignored = 0;
  try {
    int result = bmc(fn, cache, bound, nullptr, &ignored, fold ? &prefix : nullptr,
                     nullptr, nullptr, nullptr, {}, nullptr, nullptr, {}, false, &probe);
    if (result == 1)
      return Trial::Confirmed;
    if (auto *part = std::get_if<InputProbe::Leak>(&probe.policy)) {
      if (part->coverage == InputProbe::Leak::Complete)
        return Trial::Complete;
      if (part->coverage == InputProbe::Leak::Prefix)
        return Trial::Prefix;
    }
    if (result == BoundTooSmall && proposal && !proposal->used)
      return Trial::UnusedProposal;
    return Trial::Inconclusive;
  } catch (const vereda::Unsupported &) {
    return Trial::Unsupported;
  }
}

// Repeating a single value cannot reach disjoint input intervals. Associate
// comparison endpoints with individual calls, including values read back
// from a constant offset. These are proposals only. Aliasing or intervening
// stores can make a proposal useless, but the ordinary replay executes all
// stores and checks every branch on the substituted values.
static DenseMap<const CallBase *, const ConstantFP *>
floatingEndpoints(ArrayRef<const CallInst *> sites, const Module &module) {
  DenseMap<const CallBase *, const ConstantFP *> result;
  if (sites.empty())
    return result;
  const auto &dl = module.getDataLayout();
  auto address = [&](const Value *v) {
    int64_t offset;
    auto *base = GetPointerBaseWithConstantOffset(v, offset, dl);
    return std::make_pair(base, offset);
  };
  DenseMap<std::pair<const Value *, int64_t>, const CallInst *> stores;
  for (auto *site : sites) {
    result[site] = nullptr;
    for (auto *u : site->users())
      if (auto *st = dyn_cast<StoreInst>(u))
        stores[address(st->getPointerOperand())] = site;
  }
  DenseMap<const CallBase *, const ConstantFP *> upper;
  for (auto &fn : module)
    for (auto &bb : fn)
      for (auto &i : bb)
        if (auto *cmp = dyn_cast<FCmpInst>(&i)) {
          const Value *v = cmp->getOperand(0);
          const auto *k = dyn_cast<ConstantFP>(cmp->getOperand(1));
          if (!k) {
            k = dyn_cast<ConstantFP>(v);
            v = cmp->getOperand(1);
          }
          if (!k || !k->getValueAPF().isFinite())
            continue;
          auto *site = dyn_cast<CallInst>(v);
          if (auto *load = dyn_cast<LoadInst>(v))
            site = stores.lookup(address(load->getPointerOperand()));
          if (!site || site->getType() != k->getType())
            continue;
          auto it = result.find(site);
          if (it == result.end())
            continue;
          if (!it->second || k->getValueAPF() < it->second->getValueAPF())
            it->second = k;
          auto &high = upper[site];
          if (!high || k->getValueAPF() > high->getValueAPF())
            high = k;
        }
  // Complement endpoint probes by proposing the center of the input
  // box. Halve first to avoid overflow. Only suggest a single additional
  // replay, with no Cartesian product of all possible assignments.
  const ConstantFP *first = nullptr;
  bool novel = false;
  for (auto &[site, low] : result) {
    if (!low)
      continue;
    auto *high = upper.lookup(site);
    if (low != high) {
      auto half = [](const ConstantFP *v) {
        return scalbn(v->getValueAPF(), -1, APFloat::rmNearestTiesToEven);
      };
      auto mid = half(low);
      mid.add(half(high), APFloat::rmNearestTiesToEven);
      if (low->getValueAPF() < mid && mid < high->getValueAPF()) {
        low = ConstantFP::get(site->getContext(), mid);
        novel = true;
      }
    }
    if (!first)
      first = low;
    novel |= low != first;
  }
  if (!novel)
    result.clear();
  return result;
}

static int run(int argc, char **argv) {
  cl::SetVersionPrinter(printVersion);
  bool hiddenHelp = false;
  for (int i = 1; i < argc; ++i)
    if (StringRef(argv[i]) == "--help-hidden" || StringRef(argv[i]) == "--help-list-hidden" ||
        StringRef(argv[i]) == "-help-hidden" || StringRef(argv[i]) == "-help-list-hidden")
      hiddenHelp = true;
  if (!hiddenHelp)
    cl::HideUnrelatedOptions(veredaOptions);
  // With an error stream, a bad option returns false instead of exiting with 1.
  if (!cl::ParseCommandLineOptions(argc, argv, "Vereda: LLVM-IR verifier\n", &errs()))
    return ErrorExit;
  if (kInductionParallel)
    kInduction = true;
  if (kInductionParallel && dumpSMTToo && dumpDir.empty()) {
    errs() << "vereda: --k-induction-parallel with --dump-smt-too requires --dump-dir\n";
    return ErrorExit;
  }
  if ((memoryLeakCheck || noReachableMemoryLeak) && property != Property::All) {
    errs() << "vereda: --memory-leak-check and --no-reachable-memory-leak require "
              "--property all\n";
    return ErrorExit;
  }
  if (noReachableMemoryLeak && !memoryLeakCheck) {
    errs() << "vereda: --no-reachable-memory-leak requires --memory-leak-check\n";
    return ErrorExit;
  }
  if (deadlockCheck && property != Property::All) {
    errs() << "vereda: --deadlock-check requires --property all\n";
    return ErrorExit;
  }
  if (freshSolver && incrementalSolver) {
    errs() << "vereda: --fresh-solver conflicts with --incremental-solver\n";
    return ErrorExit;
  }
  if (noUnwindingAssertions && property == Property::Termination) {
    errs() << "vereda: --no-unwinding-assertions conflicts with --property termination\n";
    return ErrorExit;
  }
  if (noAssertions && property == Property::UnreachCall) {
    errs() << "vereda: --no-assertions conflicts with --property unreach-call\n";
    return ErrorExit;
  }
  if (!ubPointerCheck &&
      (property == Property::ValidFree || property == Property::ValidMemSafety)) {
    errs() << "vereda: --ub-pointer-check=false conflicts with --property "
           << (property == Property::ValidFree ? "valid-free" : "valid-memsafety") << "\n";
    return ErrorExit;
  }
  SmallVector<StringRef, 4> sets;
  StringRef(unwindSetName).split(sets, ',', -1, false);
  for (StringRef set : sets) {
    auto [rest, nr] = set.rsplit(':');
    auto [name, idx] = rest.rsplit(':');
    unsigned number, bound;
    if (name.empty() || idx.getAsInteger(10, number) || nr.getAsInteger(10, bound)) {
      errs() << "vereda: --unwindsetname: bad entry " << set << "\n";
      return ErrorExit;
    }
    name = name.substr(name.rfind('@') + 1); // c:@F@name# or file.c@name
    name.consume_back("#");
    loopBounds[{name.str(), number}] = bound;
  }
  if (dumpDir.getNumOccurrences() && !dumpIROnly && !dumpIRToo && !dumpSMTOnly && !dumpSMTToo) {
    errs() << argv[0] << ": --dump-dir needs a --dump-* flag\n";
    return ErrorExit;
  }
  if (!noBanner && !((dumpIROnly || dumpSMTOnly) && dumpDir.empty()))
    printVersion(outs());

  progress("Loading " + inputFile);
  vereda::util::Stopwatch loadTime;
  LLVMContext ctx;
  // The library models sit next to the binary.
  std::string self = sys::fs::getMainExecutable(argv[0], reinterpret_cast<void *>(&printVersion));
  // The sanitizer traps on IR input that a flag turned off.
  std::set<std::string> unchecked;
  if (!trapsChecked(ubSignedOverflowCheck, &overflowCheck))
    unchecked.insert("signed-integer-overflow");
  if (!trapsChecked(unsignedOverflowCheck, &overflowCheck))
    unchecked.insert("unsigned-integer-overflow");
  if (!trapsChecked(ubShiftCheck))
    unchecked.insert("shift");
  if (!ubDivByZeroCheck)
    unchecked.insert("integer-divide-by-zero");
  if (!vlaSizeCheck || property != Property::All)
    unchecked.insert("vla-bound");
  vereda::ir::WitnessBits witnessBits;
  std::vector<vereda::analysis::CheckedSourceCongruence> sourceCongruences;
  std::string callbackRefusal;
  using vereda::ir::LassoSearch;
  LassoSearch search = LassoSearch::Ordinary;
  bool inputHasOverflowChecks = true;
  auto loadModule = [&](bool endOverflows) {
    return vereda::ir::load(inputFile, ctx, sys::path::parent_path(self), entry,
                       ubDivByZeroCheck && property == Property::All,
                       ubCountZeroCheck && property == Property::All,
                       ubFloatCastOverflowCheck && property == Property::All,
                       ubAlignmentCheck && property == Property::All,
                       ubUninitCheck && property == Property::All,
                       ubPointerCheck && (property == Property::All ||
                                          property == Property::ValidMemSafety),
                       errorLabel, unchecked,
                       property == Property::ValidMemSafety ||
                           (memoryLeakCheck && noReachableMemoryLeak),
                       ubPointerCheck && ubPointerRelationCheck && property == Property::All,
                       multiProperty, property == Property::Termination, endOverflows,
                       kInduction && property == Property::UnreachCall && !witnessFile.empty()
                           ? &witnessBits : nullptr, !invariantMarkers.empty(),
                       [&](Module &m) {
                         sourceCongruences.clear();
                         if (kInduction && property == Property::UnreachCall && !witnessFile.empty())
                           sourceCongruences = vereda::analysis::checkedSourceCongruences(m);
                       }, callbackRefusal.empty() ? search : LassoSearch::Dispatch,
                       property == Property::NoOverflow ? &inputHasOverflowChecks : nullptr);
  };
  Expected<std::unique_ptr<Module>> module = loadModule(false);
  if (!module) {
    errs() << argv[0] << ": " << toString(module.takeError()) << "\n";
    return ErrorExit;
  }
  // A closed NORMAL-mutex ownership certificate permits an exact scalar
  // proof copy. This preserves the sequential simplifications available
  // before mutex modeling, without assuming that a lock can always return.
  if (!deadlockCheck && (property == Property::UnreachCall || property == Property::All) &&
      !vereda::ir::needsThreadModel(**module) && vereda::ir::needsMutexLedger(**module)) {
    auto proof = CloneModule(**module);
    if (auto *f = proof->getFunction(entry);
        f && vereda::ir::eraseTotalSynchronization(*f))
      *module = std::move(proof);
  }
  const bool threadedInput = vereda::ir::needsThreadModel(**module);
  // A disposable child runs the ordinary sequential proof machinery on the
  // interference abstraction. Its counterexamples never escape to the user.
  if (kInduction && !deadlockCheck && !memoryLeakCheck && !multiProperty &&
      !dumpIROnly && !dumpIRToo && !dumpSMTOnly && !dumpSMTToo &&
      !noUnwindingAssertions &&
      (property == Property::NoOverflow || property == Property::ValidMemSafety) &&
      threadedInput && (*module)->getFunction(entry) &&
      vereda::analysis::maySequentializeThreads(*(*module)->getFunction(entry),
                                               property == Property::ValidMemSafety)) {
    auto proof = CloneModule(**module);
    auto *f = proof->getFunction(entry);
    if (f && vereda::analysis::sequentializeThreads(*f, property == Property::ValidMemSafety)) {
      outs().flush();
      errs().flush();
      pid_t parent = getpid();
      pid_t child = fork();
      if (child == 0) {
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != parent)
          std::_Exit(6);
        int sink = open("/dev/null", O_WRONLY);
        if (sink < 0 || dup2(sink, STDOUT_FILENO) < 0 || dup2(sink, STDERR_FILENO) < 0)
          std::_Exit(6);
        close(sink);
        *module = std::move(proof);
        // One complete base/step attempt. Failure resumes the threaded search.
        maxKStep = 1;
        unlimitedKSteps = false;
        kInductionParallel = false;
        witnessFile = "";
      } else if (child > 0) {
        int status = 0;
        pid_t waited;
        do { waited = waitpid(child, &status, 0); } while (waited < 0 && errno == EINTR);
        if (waited == child && WIFEXITED(status) && WEXITSTATUS(status) == 0) {
          info() << "Thread-modular sequential induction proves every thread\n";
          if (!witnessFile.empty())
            witnessInfo = vereda::witness::extractModuleInfo(**module);
          return successful();
        }
      }
    }
  }
  // Sequential candidates can read loop-header memory directly. The
  // thread proof also accounts for intervening writes by other threads.
  const bool sequentialInduction = kInduction && !deadlockCheck && !vereda::ir::needsThreadModel(**module);
  if (kInduction && !sequentialInduction)
    info() << "Threads detected, skipping sequential induction\n";
  // Expansion removes frames. Leak roots and return checks depend on those
  // frames. Keep the original calls for the memory properties.
  if (sequentialInduction && !memoryLeakCheck &&
      (property == Property::All || property == Property::UnreachCall ||
       (property == Property::NoOverflow && vereda::ir::hasOverflowChecks(**module))))
    if (Function *f = (*module)->getFunction(entry))
      if (Error e = vereda::ir::separateInductionCalls(*f, property == Property::UnreachCall)) {
        errs() << argv[0] << ": " << toString(std::move(e)) << "\n";
        return ErrorExit;
      }
  // The thread proof above can also build a sequential copy. Only the
  // original sequential entry is free of observations by other threads.
  if (sequentialInduction && !threadedInput && property == Property::NoOverflow &&
      !memoryLeakCheck && !multiProperty && callbackRefusal.empty() &&
      !noUnwindingAssertions && invariantMarkers.empty() && loopBounds.empty())
    if (auto *f = (*module)->getFunction(entry))
      vereda::ir::pruneOverflowSuffix(*f);
  info() << "Target: " << (*module)->getDataLayout().getPointerSizeInBits() << "-bit "
         << ((*module)->getDataLayout().isLittleEndian() ? "little" : "big") << "-endian "
         << (*module)->getTargetTriple().str() << "\n";
  info() << "IR preparation time: " << loadTime.elapsed() << "\n";
  if (dumpIROnly) {
    cl::Option *boundFlags[] = {&unwind, &maxKStep, &unlimitedKSteps, &kStep};
    for (cl::Option *o : boundFlags)
      if (o->getNumOccurrences())
        vereda::util::warning("--" + o->ArgStr +
                              " has no effect with --dump-ir-only, which exits before the walk");
  }
  if (dumpIROnly || dumpIRToo) {
    if (!dump("ir.ll", [&](raw_ostream &os) { (*module)->print(os, nullptr); }))
      return ErrorExit;
    if (dumpIROnly)
      return 0;
  }
  info() << "Checks: " << checkFamilies(**module) << "\n";
  if (!witnessFile.empty())
    witnessInfo = vereda::witness::extractModuleInfo(**module);
  Function *fn = (*module)->getFunction(entry);
  if (!fn || fn->isDeclaration()) {
    errs() << argv[0] << ": no function " << entry << "\n";
    return ErrorExit;
  }

  // Sequential proofs cannot discharge the concurrent ledger's obligations.
  const bool threaded = deadlockCheck || vereda::ir::needsThreadModel(**module);
  if (threaded && !deadlockCheck && property == Property::NoDataRace &&
      vereda::analysis::provesRaceFreedom(*fn)) {
    results();
    outs() << "\nStatic race check proved every shared access pair safe\n\n";
    return finish(successful());
  }
  if (threaded && !deadlockCheck && property == Property::NoDataRace &&
      vereda::analysis::protocolRaceInvariant(*fn)) {
    results();
    outs() << "\nProtocol invariant excludes every conflicting access pair\n\n";
    return finish(successful());
  }
  std::unique_ptr<Module> rankingModule;
  Function *rankingEntry = fn;
  bool totalSynchronization = true;
  if (!threaded && property == Property::Termination &&
      vereda::ir::usesSynchronization(**module)) {
    rankingModule = CloneModule(**module);
    rankingEntry = rankingModule->getFunction(entry);
    totalSynchronization = vereda::ir::eraseTotalSynchronization(*rankingEntry);
  }
  if (!threaded && property == Property::Termination && totalSynchronization) {
    bool ranked = false;
    // Each proof stage calls a function's loop proofs together. A fresh
    // analysis set must discard metadata from any earlier stage.
    Function *rankingFunction = nullptr;
    std::unique_ptr<vereda::walker::RankingAnalysis> rankingAnalysis;
    auto proveLoop = [&](Loop &loop, DominatorTree &dt, LoopInfo &li,
                         vereda::analysis::Loops &loops, bool fresh) {
      Function *function = loop.getHeader()->getParent();
      if (fresh || rankingFunction != function) {
        rankingFunction = function;
        rankingAnalysis = std::make_unique<vereda::walker::RankingAnalysis>(
            *function, dt, li, loops);
      }
      auto created = vereda::solver::create(solverKind, true);
      if (!created) {
        consumeError(created.takeError());
        return false;
      }
      // Keep each proof isolated. Reusing the backend with push/pop retained
      // query state and regressed the sequential-loop probe (2026-12-11 survey).
      BMCState rank(std::move(*created), *function);
      vereda::walker::Options options;
      bool proven = vereda::walker::ranking(loop, options, *rank.encoder, *rank.memory,
          [&](vereda::encode::Term bad, ArrayRef<vereda::encode::Term> watch,
              std::vector<APInt> &values) {
            for (auto term : watch)
              rank.terms.observeLayout(term);
            rank.terms.observeLayout(bad);
            bool usedChain = rank.terms.hasDeferredFreeOrder();
            auto answer = vereda::encode::checked(*rank.solver,
                rank.solver->checkSatAssuming(
                    rank.terms.withChainOrder({rank.terms.solverTerm(bad)})));
            if (answer == camada::CheckResult::UNSAT && usedChain &&
                rank.terms.hasDeferredFreeOrder()) {
              rank.terms.releaseChainOrder();
              answer = vereda::encode::checked(*rank.solver,
                  rank.solver->checkSatAssuming({rank.terms.solverTerm(bad)}));
            }
            if (answer == camada::CheckResult::SAT) {
              vereda::solver::Model model(*rank.solver, rank.terms);
              for (vereda::encode::Term term : watch) {
                const APInt *value = model.value(term);
                if (!value) {
                  values.clear();
                  break;
                }
                values.push_back(*value);
              }
            }
            return answer == camada::CheckResult::UNSAT;
          }, rankingAnalysis.get());
      ranked |= proven;
      return proven;
    };
    auto [unbounded, unseen, callback, leavesObject] =
        vereda::analysis::termination(*rankingEntry, proveLoop);
    if (!unseen.empty())
      return finish(unknown(unseen));
    callbackRefusal = callback;
    if (unbounded.empty()) {
      results();
      if (leavesObject)
        outs() << "\nObject-offset orbits and loop bounds prove termination\n\n";
      else if (ranked)
        outs() << "\nA linear ranking bounds every continuing iteration of each remaining loop\n\n";
      else
        outs() << "\nSCEV bounds every loop and no function recurses\n\n";
      successful();
      return finish(0);
    }
    // The walk may still unwind every loop within its bound.
    info() << "Termination not shown without a walk: " << unbounded << "\n";

  }

  // The certificate is a whole-function simulation, so its exact constant
  // return values are also valid for termination counterexample searches.
  if (rankingModule && totalSynchronization) {
    *module = std::move(rankingModule);
    fn = (*module)->getFunction(entry);
    if (!witnessFile.empty())
      witnessInfo = vereda::witness::extractModuleInfo(**module);
  }

  std::unique_ptr<Module> checkedModule;
  std::unique_ptr<BMCState> checkedState;
  bool checkedUnavailable = property != Property::Termination || dumpSMTOnly ||
      (callbackRefusal.empty() && !fn->hasFnAttribute("vereda.recurrent.checked"));
  auto addFalse = [&](unsigned bound) {
    if (checkedUnavailable)
      return false;
    try {
      if (!checkedModule) {
        progress("Preparing checked-arithmetic lasso search");
        auto loaded = loadModule(true);
        if (!loaded) {
          consumeError(loaded.takeError());
          checkedUnavailable = true;
          return false;
        }
        checkedModule = std::move(*loaded);
        if (!checkedModule->getFunction(entry)->hasFnAttribute("vereda.recurrent.registers") ||
            checkedModule->getFunction(entry)->hasFnAttribute("vereda.recurrent.no-cycle")) {
          checkedUnavailable = true;
          return false;
        }
        if (!unwind.getNumOccurrences() && loopBounds.empty() && callbackRefusal.empty() &&
            search == LassoSearch::Ordinary && !fn->hasFnAttribute("vereda.recurrent.restricted")) {
          Function &candidate = *checkedModule->getFunction(entry);
          auto inputs = vereda::analysis::cycleInputs(candidate, maxKStep);
          if (!inputs.empty()) {
            progress("Replaying a candidate input cycle");
            std::unique_ptr<BMCState> replay;
            if (checkedLasso(candidate, inputs.size(), replay, inputs) == LassoResult::Proven) {
              results();
              outs() << "\nVERIFICATION FAILED\n";
              svcomp("FALSE_TERMINATION");
              return true;
            }
          }
        }
        if (dumpIRToo)
          dump("ir-lasso.ll", [&](raw_ostream &os) { checkedModule->print(os, nullptr); });
      }
      auto result = checkedLasso(*checkedModule->getFunction(entry), bound, checkedState);
      checkedUnavailable = result == LassoResult::Finished;
      if (checkedUnavailable) {
        checkedState.reset();
        checkedModule.reset();
      }
      if (result != LassoResult::Proven)
        return false;
      results();
      outs() << "\nVERIFICATION FAILED\n";
      svcomp("FALSE_TERMINATION");
      return true;
    } catch (const vereda::Unsupported &e) {
      info() << "Checked lasso unavailable: " << e.what() << "\n";
      checkedUnavailable = true;
      return false;
    }
  };

  // A set certificate need not contain a short repeated state. Give the
  // checked copy its first reachable headers before waiting for an exact
  // recurrence hint from the ordinary walk. Keep an open search resumable.
  if (property == Property::Termination && !dumpSMTOnly && callbackRefusal.empty() &&
      fn->hasFnAttribute("vereda.recurrent.checked")) {
    unsigned bound = unwind.getNumOccurrences() ? unwind.getValue() : maxKStep.getValue();
    if (bound && addFalse(std::min(bound, 2u)))
      return finish(1);
  }

  if (property == Property::Termination && !dumpSMTOnly && callbackRefusal.empty()) {
    // Always give the original search its full opportunity. Cutting
    // calls may remove a necessary initializer, and a fixed heap object
    // can be audited even when it exceeds the promotion capacity.
    unsigned bound = unwind.getNumOccurrences() ? unwind.getValue() : maxKStep.getValue();
    auto probe = [&](LassoSearch kind, unsigned limit) {
      search = kind;
      checkedUnavailable = false;
      bool proven = bound && addFalse(std::min(bound, limit));
      // In particular, an open bound contributes no state or evidence
      // to a subsequent search on a different graph.
      checkedUnavailable = true;
      checkedState.reset();
      checkedModule.reset();
      return proven;
    };
    constexpr unsigned traversal = vereda::ir::recurrentArrayLimit + 1;
    auto site = fn->getFnAttribute("vereda.recurrent.restricted");
    if (site.isValid() &&
        probe(LassoSearch::Ordinary, site.getValueAsString() == "array" ? traversal : 2u))
      return finish(1);
    if (fn->hasFnAttribute("vereda.recurrent.heap") && probe(LassoSearch::Heap, traversal))
      return finish(1);
    if (fn->hasFnAttribute("vereda.recurrent.dispatch") && probe(LassoSearch::Dispatch, 2u))
      return finish(1);
  }
  // A short cycle can bypass every opaque call. Only a checked repeated
  // state on the restricted copy can change the original UNKNOWN verdict.
  if (!callbackRefusal.empty()) {
    unsigned bound = unwind.getNumOccurrences() ? unwind.getValue() : maxKStep.getValue();
    if (bound && addFalse(std::min(bound, 2u)))
      return finish(1);
    refuseCallbacks = true;
  }

  // A pass may remove a check using facts invalidated by another thread.
  // In that case only the absence of checks before preparation is conclusive.
  if (property == Property::NoOverflow && (!threaded || !inputHasOverflowChecks) &&
      !vereda::ir::hasOverflowChecks(**module)) {
    results();
    outs() << (threaded ? "\nNo overflow check in threaded input or prepared IR\n\n"
                        : "\nNo overflow check is left after IR preparation\n\n");
    successful();
    return finish(0);
  }

  if (incrementalBMC && noIncrementalBMC) {
    errs() << argv[0] << ": --incremental-bmc conflicts with --no-incremental-bmc\n";
    return ErrorExit;
  }
  // All base and step walks below use the prepared module. The independent
  // clones used for ranking and checked lassos have their own lifetimes.
  vereda::walker::ModuleCache moduleCache;
  // Explicit global or per-loop bounds select plain BMC by default.
  if (!incrementalBMC.getNumOccurrences())
    incrementalBMC = !noIncrementalBMC && !unwind.getNumOccurrences() && loopBounds.empty();
  // A violation witness comes only from the base case, whose model is a real
  // path from entry; the inductive step starts from a havocked state and
  // never answers FALSE, so its model is never written as a witness.
  if (kInduction && (!incrementalBMC || noUnwindingAssertions)) {
    errs() << "vereda: --k-induction needs incremental BMC and unwinding assertions\n";
    return ErrorExit;
  }
  if (!incrementalBMC) {
    cl::Option *boundFlags[] = {&maxKStep, &unlimitedKSteps, &kStep};
    for (cl::Option *o : boundFlags)
      if (o->getNumOccurrences()) {
        errs() << argv[0] << ": --" << o->ArgStr
               << " needs incremental BMC, which --no-incremental-bmc and --unwind turn off\n";
        return ErrorExit;
      }
  } else if (!kStep) {
    errs() << argv[0] << ": --k-step must be at least 1\n";
    return ErrorExit;
  } else if (unwind || !loopBounds.empty()) {
    errs() << argv[0] << ": --incremental-bmc chooses the bound and checks it\n";
    return ErrorExit;
  }
  std::vector<vereda::analysis::Candidate> closureProposals;
  // This proof needs neither an induction step nor a particular bound.
  // Leave requested unwinding checks and formula dumps to the walk.
  if (property == Property::UnreachCall && !multiProperty && !noScalarReachability &&
      !unwind.getNumOccurrences() && loopBounds.empty() &&
      !dumpSMTOnly && !dumpSMTToo && invariantMarkers.empty()) {
    using vereda::analysis::Exclusion;
    std::vector<const Instruction *> unknownTargets;
    std::vector<vereda::analysis::ScalarFact> facts;
    auto proof = vereda::analysis::excludesErrorCalls(
        *fn, !incrementalBMC, unknownTargets, witnessInfo && !noUnwindingAssertions ? &facts : nullptr);
    // Keep explicit induction limits and their step diagnostics intact.
    bool defaultLimit = kInduction && !maxKStep.getNumOccurrences();
    vereda::analysis::ClosurePath path;
    if (proof == Exclusion::None && sequentialInduction && defaultLimit && incrementalBMC &&
        vereda::analysis::stateClosure(*fn, closureProposals, path)) {
      results();
      info() << "Finite loop state closure excludes all error calls\n";
      return finish(successful());
    }
    if (!path.inputs.empty() && !vereda::ir::needsThreadModel(*fn->getParent())) {
      progress("Replaying candidate inputs from finite state closure");
      unsigned bound = std::max(1u, path.visits);
      if (!unlimitedKSteps)
        bound = std::min(bound, maxKStep.getValue());
      if (tryInput(*fn, moduleCache, bound, {InputProbe::Closure{path.inputs, path.edges}}) ==
          Trial::Confirmed)
        return 1;
    }
    if (proof == Exclusion::Invariant || (defaultLimit && proof == Exclusion::NoTarget)) {
      for (const auto *site : unknownTargets)
        vereda::util::warning("call through a pointer to no function of the program at " +
                              vereda::ir::location(*site).display());
      results();
      info() << (proof == Exclusion::Invariant ? "Invariant global loads exclude all error calls\n"
                                              : "No reachable error calls\n");
      return finish(successful(scalarInvariants(*fn, facts, witnessBits)));
    }
  }
  // Restrict probes to scalar numeric nondeterminism. Other input models
  // retain their existing search. Constants include assumed interval ends.
  std::vector<APFloat> floatInputs;
  SmallVector<const CallInst *> floatSites;
  bool numericInputs = true, hasFloatInput = false;
  std::vector<const fltSemantics *> inputSemantics;
  for (auto &function : *fn->getParent())
    for (auto &block : function)
      for (auto &instruction : block) {
        if (auto *call = dyn_cast<CallBase>(&instruction))
          if (auto *callee = dyn_cast<Function>(call->getCalledOperand()->stripPointerCasts()))
            if (callee->getName().starts_with("__VERIFIER_nondet_")) {
              auto *type = call->getType();
              hasFloatInput |= type->isFloatingPointTy();
              if (type->isFloatingPointTy() &&
                  !callee->getName().starts_with("__VERIFIER_nondet_uninitialised"))
                if (auto *site = dyn_cast<CallInst>(call))
                  floatSites.push_back(site);
              if (type->isFloatingPointTy() &&
                  !llvm::is_contained(inputSemantics, &type->getFltSemantics()))
                inputSemantics.push_back(&type->getFltSemantics());
              // IR preparation's stand-ins for uninitialised memory are not
              // inputs; a pointer one stays symbolic in the probe.
              numericInputs &= type->isIntegerTy() || type->isFloatingPointTy() ||
                               callee->getName().starts_with("__VERIFIER_nondet_uninitialised");
            }
      }
  if (numericInputs && hasFloatInput && property == Property::UnreachCall &&
      !multiProperty && !dumpSMTOnly && !vereda::ir::needsThreadModel(*fn->getParent())) {
    auto add = [&](APFloat value) {
      if (!llvm::any_of(floatInputs, [&](const APFloat &old) {
            return &old.getSemantics() == &value.getSemantics() &&
                   old.bitcastToAPInt() == value.bitcastToAPInt();
          }))
        floatInputs.push_back(value);
    };
    for (const auto *semantics : inputSemantics) {
      for (bool negative : {false, true}) {
        add(APFloat::getZero(*semantics, negative));
        add(APFloat::getInf(*semantics, negative));
        add(APFloat::getSmallest(*semantics, negative));
        add(APFloat::getSmallestNormalized(*semantics, negative));
        auto largestSubnormal = APFloat::getSmallestNormalized(*semantics, negative);
        largestSubnormal.next(!negative);
        add(largestSubnormal);
        add(APFloat::getLargest(*semantics, negative));
      }
    }
    add(APFloat(1.0));
    add(APFloat(-1.0));
    add(APFloat::getNaN(APFloat::IEEEdouble()));
    for (auto &function : *fn->getParent())
      for (auto &block : function)
        for (auto &instruction : block)
          if (isa<FCmpInst>(instruction))
            for (auto &operand : instruction.operands())
              if (auto *constant = dyn_cast<ConstantFP>(operand)) {
                add(constant->getValueAPF());
                for (const auto *semantics : inputSemantics) {
                  auto endpoint = constant->getValueAPF();
                  bool losesInfo;
                  endpoint.convert(*semantics, APFloat::rmNearestTiesToEven, &losesInfo);
                  add(endpoint);
                  auto below = endpoint, above = endpoint;
                  below.next(true);
                  above.next(false);
                  add(below);
                  add(above);
                }
              }
    // Keep the existing diagonal probes first. The additional tuple uses
    // a comparison-derived value at each matched site and zero elsewhere.
    for (size_t n = 0; n <= floatInputs.size(); ++n) {
      DenseMap<const CallBase *, const ConstantFP *> endpoints;
      if (n == floatInputs.size()) {
        endpoints = floatingEndpoints(floatSites, *fn->getParent());
        if (endpoints.empty())
          break;
      }
      const auto &value = endpoints.empty() ? floatInputs[n] : floatInputs.front();
      InputProbe::Proposal proposal{value, endpoints.empty() ? nullptr : &endpoints};
      auto result = tryInput(*fn, moduleCache, incrementalBMC ? maxKStep.getValue() : unwind,
                             {proposal});
      if (result == Trial::Confirmed)
        return 1;
      // Only the floating value varies between fresh walks. If the walk
      // never read it, no other candidate can change the path. The ordinary
      // symbolic search still runs with unrestricted integer inputs.
      if (result == Trial::UnusedProposal)
        break;
    }
  }
  if (!incrementalBMC)
    return bmc(*fn, moduleCache, unwind, &*module, nullptr, nullptr, nullptr, nullptr, nullptr,
               addFalse);
  // --dump-smt-only solves nothing, so no verdict ends an unlimited run on a
  // loop that never finishes: it dumps a formula per bound until stopped.
  if (dumpSMTOnly && unlimitedKSteps)
    vereda::util::warning("--dump-smt-only with --unlimited-k-steps dumps a formula for every "
                          "bound and does not stop on its own");
  // When bound k cuts a loop whose maximum trip count SCEV knows, the bounds
  // below the one that unwinds it only add iterations of that loop, and a bug
  // one of them finds, every larger bound finds too. Those bounds are skipped,
  // but the bound at most doubles, so that a bug in an early iteration of a
  // long loop does not wait for a walk of all of it. The largest bound is
  // never skipped.
  unsigned unwindsAt = 0, walked = 0;
  std::unique_ptr<BMCState> retained;
  vereda::walker::InductionCalls calls;
  auto stepHeaders = sequentialInduction ? vereda::walker::inductionHeaders(*fn, &calls)
                                        : std::vector<const BasicBlock *>{};
  if (stepHeaders.empty())
    stepHeaders.push_back(nullptr);
  std::vector<vereda::walker::InductionCalls::Path> firstPaths(stepHeaders.size());
  for (size_t i = 0; i < stepHeaders.size(); ++i)
    if (stepHeaders[i])
      firstPaths[i] = calls.firstPath(*stepHeaders[i]);
  bool repeatedEntries = any_of(firstPaths, [](const auto &path) { return !path.empty(); });
  std::vector<InnerRefinement> refinements;
  std::vector<std::unique_ptr<BMCState>> retainedSteps(stepHeaders.size());
  // LoopInfo's order is not program order. A completed loop can lose its
  // step only after every loop that can lead into it has been retired.
  // Control leads from an instruction to the end of its block and on to the
  // successors, into the functions named on the way and, from a function
  // not entered that way, back to just after every instruction that names
  // it. A use that is not an instruction leaves the callers unknown: every
  // loop leads into such a function, and a loop that returns from one leads
  // into every other loop. With threads a loop also leads into every loop
  // of another function.
  std::vector<std::vector<size_t>> stepPredecessors(stepHeaders.size());
  for (size_t i = 0; i < stepHeaders.size(); ++i) {
    if (!stepHeaders[i])
      continue;
    std::set<std::pair<const Instruction *, bool>> reached;
    std::vector<std::pair<const Instruction *, bool>> pending{{&stepHeaders[i]->front(), true}};
    bool anywhere = false;
    for (const Function &f : **module)
      if (!f.isDeclaration() &&
          llvm::any_of(f.users(), [](const User *user) { return !isa<Instruction>(user); }))
        pending.push_back({&f.getEntryBlock().front(), false});
    while (!pending.empty()) {
      auto [from, returns] = pending.back();
      pending.pop_back();
      if (!reached.insert({from, returns}).second)
        continue;
      const BasicBlock *bb = from->getParent();
      for (const Instruction &inst : make_range(from->getIterator(), bb->end()))
        for (const Use &op : inst.operands())
          if (const auto *callee = dyn_cast<Function>(op->stripPointerCasts());
              callee && !callee->isDeclaration())
            pending.push_back({&callee->getEntryBlock().front(), false});
      for (const BasicBlock *next : successors(bb))
        pending.push_back({&next->front(), returns});
      if (returns)
        for (const User *user : bb->getParent()->users()) {
          const auto *inst = dyn_cast<Instruction>(user);
          if (!inst)
            anywhere = true;
          else if (const Instruction *after = inst->getNextNode())
            pending.push_back({after, true});
          else
            for (const BasicBlock *next : successors(inst->getParent()))
              pending.push_back({&next->front(), true});
        }
    }
    for (size_t j = 0; j < stepHeaders.size(); ++j)
      if (i != j && (anywhere ||
                     (threadedInput && stepHeaders[i]->getParent() != stepHeaders[j]->getParent()) ||
                     reached.contains({&stepHeaders[j]->front(), true}) ||
                     reached.contains({&stepHeaders[j]->front(), false})))
        stepPredecessors[j].push_back(i);
  }
  std::vector<bool> retired(stepHeaders.size(), false), stepHolds(stepHeaders.size(), false),
      stepSettled(stepHeaders.size(), false);
  std::vector<unsigned> solvedDepth(stepHeaders.size(), 0);
  std::vector<bool> stepLimited(stepHeaders.size(), false);
  bool stepUnavailable = false;
  bool additionalRecurrences = false;
  ModuleSlotTracker candidateSlots(fn->getParent(), false);
  std::vector<std::unique_ptr<Module>> marked;
  vereda::walker::Candidates candidates;
  if (sequentialInduction)
    candidates.list = vereda::analysis::reachableCandidates(
        *fn, false, property == Property::NoOverflow,
        {property == Property::UnreachCall, multiProperty});
  std::vector<vereda::analysis::Candidate> affine;
  // The first step gets the plain differences between counters. The other
  // equalities can be slow to check, so they wait for the retry below. This
  // is the split the separate difference producer had.
  if (sequentialInduction) {
    vereda::util::Stopwatch affineTime;
    info() << "Starting affine analysis\n";
    outs().flush();
    vereda::analysis::AffineStats affineStats;
    affine = vereda::analysis::affineCandidates(
        *fn, {property == Property::UnreachCall, multiProperty}, &affineStats);
    info() << "Affine analysis coordinates: " << affineStats.coordinates
           << " in " << affineStats.hulls << " hulls, " << affine.size()
           << " equalities\n";
    for (const auto &c : affine)
      if (vereda::analysis::isDifference(c) &&
          llvm::none_of(candidates.list, [&](const auto &known) {
            return vereda::analysis::sameAffineEquality(known, c);
          }))
        candidates.list.push_back(c);
    info() << "Affine analysis time: " << affineTime.elapsed() << "\n";
    outs().flush();
  }
  for (auto &c : closureProposals)
    candidates.list.push_back(std::move(c));
  if (sequentialInduction && !invariantMarkers.empty()) {
    size_t before = candidates.list.size();
    for (const auto &spec : invariantMarkers) {
      auto [origin, path] = StringRef(spec).split(':');
      auto copy = vereda::ir::loadMarkers(path, ctx);
      if (!copy) {
        info() << "Dropped witness " << origin << ": " << toString(copy.takeError()) << "\n";
        continue;
      }
      auto reason = vereda::analysis::witnessCandidate(**module, **copy, origin, candidates.list);
      if (!reason.empty()) {
        info() << "Dropped witness " << origin << ": " << reason << "\n";
        continue;
      }
      marked.push_back(std::move(*copy));
      info() << "Imported " << candidates.list.back().describe(candidateSlots) << "\n";
    }
    size_t count = candidates.list.size() - before;
    info() << "Imported " << count << " witness candidate" << (count == 1 ? "" : "s") << "\n";
  }
  for (const auto &c : candidates.list)
    info() << "Loop invariant candidate " << c.describe(candidateSlots) << "\n";
  std::vector<bool> retiredBaseHolds(candidates.list.size(), false);
  // A proof can finish before a later call is reached by the base.
  // Keep one source property table across all copies of the candidates.
  vereda::walker::ProofProperties proofProperties;
  if (repeatedEntries && multiProperty)
    candidates.properties = &proofProperties;
  // One copy per loop's step: each records the indices of its own checks.
  std::vector<vereda::walker::Candidates> stepCandidates(stepHeaders.size(), candidates);
  // Retry the step that blocked the previous round before validating new
  // hypotheses in steps whose safety goals already held.
  size_t firstStep = 0;
  size_t blockedStep = 0;
  std::vector<std::optional<StepInputs>> samples(stepHeaders.size());
  bool additionalHypotheses = false;
  // Octagon projections not yet proposed. A known claim can make one look
  // redundant and then fail its own check, so nothing here is given up.
  std::vector<vereda::analysis::Candidate> projections;
  std::optional<StepInputs> projectionSample;
  // Take the projections that the blocked step's current claims and the
  // queued ones neither imply nor make useless on the sampled step model.
  auto takeProjections = [&](std::vector<vereda::analysis::Candidate> queued) {
    std::vector<vereda::analysis::Candidate> original, taken, kept;
    for (const auto &c : stepCandidates[blockedStep].list)
      (is_contained(candidates.list, c) ? original : queued).push_back(c);
    for (const auto &c : projections) {
      auto covers = [&](const auto &known) {
        // A newly queued equality can fail induction when its low bits
        // are preserved. Retain the congruence as an independent
        // obligation. Scaled low-bit equations are still duplicates.
        // A stronger queued stride can fail across wrap even though
        // its divisor is inductive. Check the divisor independently.
        if (c.modulus && known.modulus &&
            (c.modulus->getBitWidth() != known.modulus->getBitWidth() ||
             *c.modulus != *known.modulus))
          return false;
        if (c.modulus && !known.modulus &&
            llvm::any_of(known.terms, [](const auto &term) { return term.second[0]; }))
          return false;
        return vereda::analysis::coversOctagon(known, c);
      };
      auto implies = [&](const auto &known) {
        return vereda::analysis::coversOctagon(known, c);
      };
      bool redundant = llvm::any_of(original, implies) || llvm::any_of(queued, covers) ||
                       llvm::any_of(taken, covers) ||
                       vereda::analysis::preferExistingBasis(c, original, queued);
      (redundant ? kept : taken).push_back(c);
    }
    if (!taken.empty() && projectionSample &&
        !strengthenStep(*projectionSample, original, queued, taken))
      taken.clear();
    else
      projections = std::move(kept);
    return taken;
  };
  std::map<const BasicBlock *, bool> witnessReached;
  std::vector<const BasicBlock *> latestFinished;
  std::vector<bool> latestBaseHolds;
  bool latestFiniteBase = false;
  bool firstWalk = true;
  bool inductionStorageExhausted = false;
  bool baseHasAdvanced = false;
  unsigned nextExact = 8;
  // Solves bound k again under the exact order if a bound deferred.
  auto exactBaseAt = [&](unsigned bound) {
    if (!deferredBound)
      return BoundTooSmall;
    exactBase = true;
    unsigned ignored = 0;
    int r = bmc(*fn, moduleCache, bound, nullptr, &ignored);
    exactBase = false;
    return r;
  };
  for (unsigned k = 1; unlimitedKSteps || k <= maxKStep; k += kStep) {
    if (!inductionStorageStop.empty()) {
      info() << "Abandoning induction after retained storage exhaustion; continuing base checks\n";
      outs().flush();
      for (auto &step : retainedSteps)
        step.reset();
      if (workers.step())
        retained.reset(); // Only the base process still needs its prefix.
      inductionStorageExhausted = true;
      inductionStorageStop.clear();
    }
    // The base and step bounds can differ after a cooperative retry. Keep
    // the intervening induction opportunities and reuse the larger exact
    // prefix; an incremental walk must never move backwards.
    if (!workers.step() && k > walked && (unlimitedKSteps || k + kStep <= maxKStep) &&
        k < std::min(unwindsAt, nextDoublingBound(walked)))
      continue;
    // Extend the prefix stopped at the cut loop or recursive call when the walk
    // kept one (see walker::Incremental); otherwise start afresh.
    if (!workers.step())
      progress("Checking bound k = " + std::to_string(k));
    std::vector<const BasicBlock *> finishedLoops;
    std::vector<bool> baseHolds;
    bool checkedCandidate = false;
    bool finiteBase = false;
    // Fork on the first open bound. Both sides inherit the same base
    // prefix for candidate initiation. Only the base extends it thereafter,
    // except when the step needs the exact solver state for a witness.
    const size_t flags = sizeof(k) + 2;
    const size_t width = flags + 2 * stepHeaders.size() + candidates.list.size();
    if (workers.step()) {
      // The step is the parent. Claiming UNKNOWN here would kill a live
      // base. Drain its bounds until the ordinary handshake forwards its
      // verdict (including UNKNOWN), or the worker disconnects.
      auto data = workers.next();
      while (inductionStorageExhausted && !data.empty())
        data = workers.next();
      if (data.empty())
        return finish(unknown("base worker lost after completed bounds"));
      std::memcpy(&k, data.data(), sizeof(k));
      if (data[sizeof(k) + 1])
        incomplete = "base case incomplete";
      finiteBase = data[sizeof(k)];
      for (size_t j = 0; j < stepHeaders.size(); ++j)
        if (data[flags + j])
          finishedLoops.push_back(stepHeaders[j]);
      baseHolds.assign(data.begin() + flags + 2 * stepHeaders.size(), data.end());
      for (size_t j = 0; j < stepHeaders.size(); ++j)
        witnessReached[stepHeaders[j]] = data[flags + stepHeaders.size() + j];
      baseHasAdvanced = baseHasAdvanced || (walked != 0 && k > walked);
      walked = k;
    } else if (k <= walked) {
      finishedLoops = latestFinished;
      baseHolds = latestBaseHolds;
      finiteBase = latestFiniteBase;
    } else {
      if (int r = bmc(*fn, moduleCache, k, &*module, &unwindsAt, &retained,
                      sequentialInduction ? &finishedLoops : nullptr,
                      sequentialInduction ? &candidates : nullptr,
                      sequentialInduction ? &baseHolds : nullptr, addFalse, &checkedCandidate,
                      sequentialInduction ? &finiteBase : nullptr, {}, false, nullptr, stepHeaders);
          r != BoundTooSmall)
        return r;
      baseHasAdvanced = baseHasAdvanced || (walked != 0 && k > walked);
      walked = k;
      latestFinished = finishedLoops;
      latestBaseHolds = baseHolds;
      latestFiniteBase = finiteBase;
    }
    // A run without a last bound (--unlimited-k-steps) must still meet a
    // failure only the exact order allows. Decide exactly at bounds 8, 64,
    // 512, ...: each walk is at least eight times as deep as the last, so
    // they cost a bounded share of the run. Bound 1 is left out: deciding it
    // exactly is the cost the chain order avoids on large layouts.
    if (deferredBound && walked >= nextExact) {
      while (nextExact <= walked)
        nextExact *= 8;
      if (int r = exactBaseAt(walked); r != BoundTooSmall)
        return r;
    }
    if (workers.base()) {
      std::vector<char> data(width);
      std::memcpy(data.data(), &k, sizeof(k));
      data[sizeof(k)] = finiteBase;
      data[sizeof(k) + 1] = !incomplete.empty();
      if (witnessInfo && property == Property::UnreachCall && retained)
        for (size_t j = 0; j < stepHeaders.size(); ++j)
          data[flags + stepHeaders.size() + j] = retained->reachedHeader(stepHeaders[j]);
      for (size_t j = 0; j < stepHeaders.size(); ++j)
        data[flags + j] = llvm::is_contained(finishedLoops, stepHeaders[j]);
      std::copy(baseHolds.begin(), baseHolds.end(), data.begin() + flags + 2 * stepHeaders.size());
      workers.publish(data);
      continue;
    }
    if (sequentialInduction && !inductionStorageExhausted && kInductionParallel && !workers.step() && !dumpSMTOnly &&
        maxInductiveStep &&
        incomplete.empty() && (unlimitedKSteps || uint64_t(k) + kStep <= maxKStep) &&
        hasSafetyStep()) {
      outs().flush();
      errs().flush();
      std::fflush(nullptr);
      if (!workers.start(width)) {
        errs() << "vereda: cannot start parallel induction: " << strerror(errno) << "\n";
        return ErrorExit;
      }
      if (workers.base()) {
        candidates.observeBaseHeaders = false;
        if (retained)
          retained->baseCandidates.observeBaseHeaders = false;
        continue;
      }
    }
    bool changed = false, retiredMore;
    do {
      retiredMore = false;
      for (size_t j = 0; j < stepHeaders.size(); ++j) {
        // A finished header has every claim of every invocation the base
        // walked proved, and its retired predecessors leave no invocation
        // beyond that walk.
        if (!retired[j] && stepHeaders[j] &&
            llvm::is_contained(finishedLoops, stepHeaders[j]) &&
            llvm::all_of(stepPredecessors[j], [&](size_t i) { return retired[i]; })) {
          retired[j] = true;
          finishedBounds[stepHeaders[j]] = k;
          changed = retiredMore = true;
          info() << "Loop " << j << " finished by base case at bound " << k << "\n";
          for (size_t n = 0; n < candidates.list.size(); ++n)
            if (candidates.list[n].header == stepHeaders[j]) {
              retiredBaseHolds[n] = baseHolds[n];
              info() << (baseHolds[n] ? "Kept" : "Dropped")
                     << " finished loop invariant candidate " << candidates.list[n].describe(candidateSlots)
                     << "\n";
            }
        }
      }
    } while (retiredMore);
    // No step checks scalar candidates at a retired loop's header. Keep
    // only those the base case proved at every visit.
    auto atRetired = [&](const auto &c) {
      // A prefix is checked again inside each preceding-loop transition,
      // including when a base summary skipped the writer's header visits.
      if (c.prefixStore)
        return false;
      for (size_t j = 0; j < stepHeaders.size(); ++j)
        if (retired[j] && c.header == stepHeaders[j]) {
          auto original = llvm::find_if(candidates.list, [&](const auto &base) {
            return base == c;
          });
          return original == candidates.list.end() ||
                 !retiredBaseHolds[original - candidates.list.begin()];
        }
      return false;
    };
    if (changed) {
      for (auto &cs : stepCandidates) {
        llvm::erase_if(cs.list, atRetired);
        cs.checks.clear();
        cs.evidence.clear();
      }
      for (auto &step : retainedSteps)
        step.reset();
      std::fill(solvedDepth.begin(), solvedDepth.end(), 0);
    }
    // An untried configuration must get its step before finite base priority
    // applies. A settled inconclusive active step prevents a proof of the
    // whole program; candidate invalidation clears its solvedDepth. Inner
    // transition approximations that may still refine do not select the order.
    bool inconclusive = false;
    for (size_t j = 0; j < stepHeaders.size(); ++j)
      inconclusive |= !retired[j] && solvedDepth[j] != 0 && stepSettled[j] && !stepHolds[j];
    // Keep an induction opportunity at the final configured bound, even if
    // the finite horizon lies beyond it. No solver budget selects the order.
    if (finiteBase && inconclusive &&
        (unlimitedKSteps || uint64_t(k) + kStep <= maxKStep)) {
      info() << "Deferring inductive step while finite base unwinding remains\n";
      continue;
    }
    // Candidate removal invalidates all dependent steps. Otherwise a capped
    // depth has the same formula and its last result stands.
    unsigned depth = inductionStorageExhausted ? 0 : std::min(k, unsigned(maxInductiveStep));
    bool linearOnly = property == Property::NoOverflow && finiteBase &&
                      (unlimitedKSteps || uint64_t(k) + kStep <= maxKStep);
    // The proof needs every unretired loop's step, so the first inconclusive
    // one ends the round. A step assumes the candidates of the loops before
    // its own, which their steps check. A changed candidate list is shared
    // with every step and restarts the round, but a settled step (one that
    // held, or was inconclusive without abstracting an inner loop) stays solved
    // at this depth unless the list changed at a header its walk evaluated: its
    // formula reads no other candidate, restore() had nothing to put back and
    // no lazy inner producer ran, so solving it again could only repeat its
    // answer. Lazy producers visit each header once; other changes drop a
    // candidate. Rejection history survives these restarts.
    vereda::solver::ProofRound proofs(stepHeaders.size() > 1 && depth != 0);
    bool stepsHold, retry;
    do {
      retry = false;
      // If every loop retired, the base case must give the verdict: it may
      // still have an open recursion obligation, which loop retirement cannot prove.
      stepsHold = sequentialInduction && depth != 0 &&
                  llvm::any_of(retired, [](bool done) { return !done; });
      for (size_t offset = 0; stepsHold && offset < stepHeaders.size(); ++offset) {
        size_t j = (firstStep + offset) % stepHeaders.size();
        if (retired[j])
          continue;
        if (solvedDepth[j] == depth &&
            !(stepLimited[j] && !stepHolds[j] && !linearOnly)) {
          stepsHold = stepHolds[j];
          continue;
        }
        auto before = stepCandidates[j].list;
        bool abstracted = false;
        auto path = firstPaths[j];
        size_t invocation = 0;
        bool holds, restart = false;
        std::vector<const BasicBlock *> dependencies;
        do {
          bool usedInner = false;
          std::optional<int> baseResult;
          auto advanceBase = [&](BaseYield reason) {
            if (workers.step() || !incomplete.empty())
              return false;
            if (reason == BaseYield::Exact && baseHasAdvanced)
              return false;
            unsigned next = nextDoublingBound(walked);
            if (!next)
              return false;
            // Keep history-driven progress linear in distinct sites. The
            // doubling window above also checks the last configured bound.
            if (reason == BaseYield::History) {
              // Prefer the prefix while its open cuts have finite bounds
              // or the saved header test folded to the loop body. A
              // symbolic exit can make deeper base solves costly.
              if (!retained || !retained->resumable() ||
                  (!latestFiniteBase && !retained->walk->foldedContinuation()))
                return false;
              next = walked + kStep;
            }
            if (reason == BaseYield::ResumeMemory)
              next = walked + kStep;
            baseHasAdvanced = true;
            const char *phase = reason == BaseYield::Exact ? " before exact inductive solving" :
                                reason == BaseYield::ResumeMemory ? " before resuming memory induction" :
                                reason == BaseYield::History ? " during historical read" :
                                reason == BaseYield::Fold ? " during inductive walk" :
                                                          " between inductive retries";
            progress("Checking base bound k = " + std::to_string(next) + phase);
            // The suspended step still refers to this IR even if the base
            // finishes its walk. Keep the module until both are destroyed.
            int r = bmc(*fn, moduleCache, next, nullptr, &unwindsAt, &retained, &latestFinished,
                        &candidates, &latestBaseHolds, addFalse, nullptr, &latestFiniteBase,
                        /*threadRefusal=*/{}, /*betweenRetries=*/reason != BaseYield::Exact,
                        nullptr, stepHeaders);
            walked = next;
            if (r != BoundTooSmall)
              baseResult = r;
            return baseResult.has_value();
          };
          // Different steps can reach the same inner loop. Share the
          // producer choices, but keep each step's rejection history.
          // Leave resumable walks and diagnostic queries alone.
          bool resume = retainedSteps[j] && retainedSteps[j]->resumable();
          // Summary objects and pointer-set candidates both require
          // solving over arbitrary memory in the step. When the reachable
          // prefix has no open safety check, try one more bound before
          // resuming that work. An open bound still needs the full step.
          if (resume && !dumpSMTOnly && !dumpSMTToo && walked == depth &&
              retained && retained->resumable() &&
              (retainedSteps[j]->memory->historyCount() ||
               llvm::any_of(stepCandidates[j].list, [](const auto &c) { return c.pointer; })) &&
              llvm::all_of(retained->checks, [&](const auto &c) {
                return c.isUnwinding() || c.baseCandidate != SIZE_MAX ||
                       retained->terms.isFalse(c.violated);
              }) && advanceBase(BaseYield::ResumeMemory))
            return *baseResult;
          auto *hints = dumpSMTOnly || dumpSMTToo || linearOnly || resume ? nullptr : &refinements;
          unsigned yieldAt = firstWalk && !workers.step() && !dumpSMTOnly && !dumpSMTToo
                                 ? nextDoublingBound(walked) : 0;
          firstWalk = false;
          auto runStep = [&] {
            bool hasPacked = any_of(stepCandidates[j].list, [](const auto &c) {
              return c.zeroExtendTerms && c.allowed.size() > 1;
            });
            return inductiveStep(*fn, moduleCache, depth, retainedSteps[j], stepUnavailable,
                                 stepCandidates[j], path, stepHeaders[j], j, invocation,
                                 &usedInner, linearOnly,
                                 (!baseHasAdvanced && hasPacked) ||
                                     (additionalHypotheses && stepHeaders.size() > 1),
                                 !additionalRecurrences && depth == 1 ? &samples[j] : nullptr,
                                 /*witnessReplay=*/false, advanceBase, hints,
                                 std::exchange(yieldAt, 0),
                                 !resume && path.empty() && !workers.step() && !deferredBound &&
                                     incomplete.empty() && stepHeaders[j] && retained &&
                                     retained->walk && retained->walk->coversEntry(stepHeaders[j], depth));
          };
          ++invocation;
          std::optional<vereda::walker::Candidates> saved;
          if (hints && any_of(*hints, [&](const auto &hint) { return hint.depth < depth; }))
            saved = stepCandidates[j];
          auto result = runStep();
          if (saved && result && !*result && !stepUnavailable) {
            info() << "Retrying inductive step without saved inner transitions\n";
            retainedSteps[j].reset();
            stepCandidates[j] = std::move(*saved);
            // Discard speculative candidate drops and stale choices. Only
            // successful ordinary refinements can repopulate the hints.
            hints->clear();
            result = runStep();
          }
          if (baseResult)
            return *baseResult;
          if (!result) {
            errs() << "vereda: " << toString(result.takeError()) << "\n";
            return finish(ErrorExit);
          }
          abstracted |= usedInner;
          holds = *result;
          if (path.empty())
            break;
          // Only one path's solver is live. Keep the union of candidate
          // dependencies so a later change invalidates the whole proof.
          retainedSteps[j].reset();
          auto &cs = stepCandidates[j];
          for (const BasicBlock *h : cs.headers)
            if (!is_contained(dependencies, h))
              dependencies.push_back(h);
          cs.headers = dependencies;
          // All paths must hold under the same hypotheses. Let the round
          // below propagate any change before starting again at path one.
          restart = before != cs.list;
        } while (holds && !restart && calls.next(path));
        // A step may have assumed what it proposed at a retired header: its
        // result does not count, and it runs again without the claim.
        size_t proposed = stepCandidates[j].list.size();
        llvm::erase_if(stepCandidates[j].list, atRetired);
        bool assumedRetired = stepCandidates[j].list.size() != proposed;
        if (assumedRetired) {
          stepCandidates[j].checks.clear();
          retainedSteps[j].reset();
        }
        restart |= assumedRetired;
        solvedDepth[j] = restart ? 0 : depth;
        stepLimited[j] = linearOnly;
        stepHolds[j] = stepsHold = holds && !restart;
        if (!stepsHold) {
          blockedStep = j;
          if (additionalHypotheses)
            firstStep = j;
        }
        stepSettled[j] = !restart && (holds || !abstracted);
        auto sameCandidate = [](const auto &left, const auto &right) { return left == right; };
        const auto &after = stepCandidates[j].list;
        if (!std::equal(before.begin(), before.end(), after.begin(), after.end(), sameCandidate)) {
          // Pair each candidate of after with one of before; the unpaired
          // ones on either side are the change.
          std::vector<size_t> from(after.size(), SIZE_MAX);
          std::vector<bool> paired(before.size());
          for (size_t m = 0; m < after.size(); ++m)
            for (size_t n = 0; n < before.size(); ++n)
              if (!paired[n] && sameCandidate(before[n], after[m])) {
                paired[n] = true;
                from[m] = n;
                break;
              }
          std::vector<const BasicBlock *> changed;
          for (size_t n = 0; n < before.size(); ++n)
            if (!paired[n])
              changed.push_back(before[n].header);
          for (size_t m = 0; m < after.size(); ++m)
            if (from[m] == SIZE_MAX)
              changed.push_back(after[m].header);
          for (size_t i = 0; i < stepHeaders.size(); ++i)
            if (i != j) {
              auto &cs = stepCandidates[i];
              bool affected = any_of(changed, [&](const BasicBlock *h) {
                return is_contained(cs.headers, h);
              });
              // A settled step keeps its evidence, check positions and retained
              // walk/solver across a change it cannot read.
              decltype(cs.evidence) evidence(after.size());
              for (size_t m = 0; m < after.size(); ++m)
                if (from[m] < cs.evidence.size())
                  evidence[m] = cs.evidence[from[m]];
              cs.evidence = std::move(evidence);
              if (affected) {
                cs.list = after;
                cs.checks.clear();
                retainedSteps[i].reset();
                solvedDepth[i] = 0;
              } else {
                decltype(cs.checks) checks(after.size(), SIZE_MAX);
                for (size_t m = 0; m < after.size(); ++m)
                  if (from[m] < cs.checks.size())
                    checks[m] = cs.checks[from[m]];
                cs.checks = std::move(checks);
                // Keep each paired candidate's id so retained candidateClaims
                // stay aligned even if another step dropped and re-proposed it.
                auto updated = after;
                for (size_t m = 0; m < updated.size(); ++m)
                  if (from[m] < cs.list.size())
                    updated[m].id = cs.list[from[m]].id;
                cs.list = std::move(updated);
              }
              // Preserve local rejection history across another loop's update.
              // Enclosing proposals are shared, so their history is shared too.
              for (const BasicBlock *generated : stepCandidates[j].relationalOuterHeaders) {
                if (!is_contained(stepCandidates[i].relationalHeaders, generated))
                  stepCandidates[i].relationalHeaders.push_back(generated);
                if (!is_contained(stepCandidates[i].relationalOuterHeaders, generated))
                  stepCandidates[i].relationalOuterHeaders.push_back(generated);
              }
            }
          // A step that did not settle may hold under the new list, or when
          // retried from scratch after restore() or inner-loop refinement.
          for (size_t i = 0; i < stepHeaders.size(); ++i)
            if (!stepSettled[i])
              solvedDepth[i] = 0;
          stepsHold = sequentialInduction;
          offset = SIZE_MAX; // the loop's increment restarts the round
        }
      }
      auto stepBlocked = [&] {
        return !stepsHold && sequentialInduction && depth != 0 && !stepUnavailable &&
               llvm::any_of(retired, [](bool done) { return !done; }) && hasSafetyStep();
      };
      // A fresh walk checks the added claims before assuming any of them.
      auto proposeToSteps = [&](const std::vector<vereda::analysis::Candidate> &added) {
        if (added.empty())
          return;
        additionalHypotheses = true;
        firstStep = blockedStep;
        for (size_t j = 0; j < stepHeaders.size(); ++j) {
          auto &list = stepCandidates[j].list;
          list.insert(list.end(), added.begin(), added.end());
          stepCandidates[j].checks.clear();
          retainedSteps[j].reset();
        }
        std::fill(solvedDepth.begin(), solvedDepth.end(), 0);
        retry = true;
      };
      if (!additionalRecurrences && stepBlocked()) {
        additionalRecurrences = true;
        auto extra = vereda::analysis::reachableCandidates(
            *fn, true, false, {property == Property::UnreachCall, multiProperty});
        auto relevantHeader = [&](const auto &c) {
          for (size_t j = 0; j < stepHeaders.size(); ++j)
            if (!retired[j] && (!stepHolds[j] || !stepSettled[j]) &&
                (!solvedDepth[j] || stepHeaders[j] == c.header ||
                 llvm::is_contained(stepCandidates[j].headers, c.header)))
              return true;
          return false;
        };
        if (depth == 1 && retainedSteps[blockedStep] &&
            stepSettled[blockedStep] && solvedDepth[blockedStep] == depth && samples[blockedStep])
          sampleAffineImages(*retainedSteps[blockedStep], *samples[blockedStep], affine);
        for (auto &c : affine) {
          auto equivalent = [&](const auto &known) {
            return vereda::analysis::sameAffineEquality(known, c);
          };
          if (!llvm::any_of(candidates.list, equivalent) && !llvm::any_of(extra, equivalent))
            extra.push_back(std::move(c));
        }
        // Relational equalities can supply independent induction hypotheses
        // even when a queued claim already excludes the step sample. Keep
        // them for the base and preservation checks rather than using that
        // single sample to discard the whole affine family.
        // The reduced domain shares the ordinary prefix and transition
        // screens. A range proposed here is never an induction assumption
        // until its entry and preservation obligations have been added.
        vereda::util::Stopwatch octagonTime;
        projections = vereda::analysis::octagonCandidates(
            *fn, {property == Property::UnreachCall, multiProperty});
        // No additional claim on a settled suffix can strengthen
        // an earlier inconclusive step that never visits that header.
        llvm::erase_if(projections, [&](const auto &c) { return !relevantHeader(c); });
        if (depth == 1)
          projectionSample = samples[blockedStep];
        auto taken = takeProjections(extra);
        if (taken.empty() && !projections.empty())
          info() << "Step model needs no additional projections (" << projections.size()
                 << " deferred)\n";
        extra.insert(extra.end(), taken.begin(), taken.end());
        info() << "Octagon analysis time: " << octagonTime.elapsed() << "\n";
        llvm::erase_if(extra, atRetired);
        // What the other producers propose, for the branch facts to keep on a side.
        auto proposed = extra;
        // A proposal already false at a concrete base visit cannot be an
        // invariant. Retire it before adding any step hypotheses or checks.
        // This is a counterexample, not a scalar-range assumption. The lazy
        // producer runs once, so rejected proposals are not regenerated.
        size_t entryRefuted = 0;
        if (retained)
          llvm::erase_if(extra, [&](const auto &c) {
            auto rejects = [&](const auto &points) {
              auto it = points.find(c.header);
              return it != points.end() && vereda::analysis::refutedByValues(c, it->second);
            };
            bool refuted = rejects(retained->baseCandidates.entryValues);
            entryRefuted += refuted;
            return refuted;
          });
        if (entryRefuted)
          info() << "Base-header refuted loop invariant candidates: " << entryRefuted << "\n";
        if (retained && !extra.empty()) {
          vereda::util::Stopwatch initiationTime;
          vereda::checks::Checks initiation;
          std::vector<size_t> positions, subset;
          for (size_t n = 0; n < extra.size(); ++n) {
            auto it = retained->baseCandidates.baseVisits.find(extra[n].header);
            if (it == retained->baseCandidates.baseVisits.end())
              continue;
            auto bad = retained->terms.boolean(false);
            bool observed = false;
            for (const auto *visits : {&it->second,
                   &retained->baseCandidates.firstBaseVisits[extra[n].header]})
              for (const auto &visit : *visits)
                if (auto violated = vereda::walker::candidateViolationAt(extra[n], visit, retained->terms)) {
                  bad = retained->terms.lor(bad, *violated);
                  observed = true;
                }
            if (observed) {
              subset.push_back(initiation.size());
              positions.push_back(n);
              initiation.push_back({vereda::checks::Property::Assertion, {},
                                    "candidate initiation", "", 0, bad});
            }
          }
          vereda::solver::Verdict checked;
          checked.status.assign(initiation.size(), vereda::solver::Status::NotChecked);
          // No candidate is assumed in this base solver. Holds results stay
          // valid while refuted proposals are removed; unknowns survive for
          // the full step, including its ordinary initiation obligations.
          vereda::solver::refuteRemaining(retained->terms, initiation, checked, subset);
          std::vector<bool> rejected(extra.size(), false);
          size_t count = 0;
          for (size_t i = 0; i < positions.size(); ++i)
            if (checked.status[i] == vereda::solver::Status::Fails) {
              rejected[positions[i]] = true;
              ++count;
            }
          size_t n = 0;
          llvm::erase_if(extra, [&](const auto &) { return rejected[n++]; });
          info() << "Base-prefix candidate checking time: " << initiationTime.elapsed()
                 << " (" << initiation.size() << " checks, " << count << " refuted)\n";
        }
        candidates.observeBaseHeaders = false;
        if (retained) {
          auto &base = retained->baseCandidates;
          base.observeBaseHeaders = false;
          base.entryValues.clear();
          base.baseVisits.clear();
          base.firstBaseVisits.clear();
        }
        for (const auto &c : extra)
          info() << "Loop invariant candidate " << c.describe(candidateSlots) << "\n";
        if (!extra.empty() && depth == 1 && retainedSteps[blockedStep] &&
            stepSettled[blockedStep] && solvedDepth[blockedStep] == depth)
          refuteOnTransition(*retainedSteps[blockedStep], extra, candidateSlots);
        if (property == Property::UnreachCall && depth == 1 && retainedSteps[blockedStep] &&
            stepSettled[blockedStep] && solvedDepth[blockedStep] == depth) {
          auto count = extra.size();
          backwardProposal(*retainedSteps[blockedStep], stepCandidates[blockedStep].list, extra);
          if (extra.size() != count)
            info() << "Loop invariant candidate " << extra.back().describe(candidateSlots) << "\n";
        }
        if (depth == 1 && stepSettled[blockedStep] &&
            solvedDepth[blockedStep] == depth && samples[blockedStep] &&
            retainedSteps[blockedStep]) {
          llvm::append_range(proposed, stepCandidates[blockedStep].list);
          info() << "Learning branch facts\n";
          vereda::util::Stopwatch branchTime;
          std::vector<std::unique_ptr<BMCState>> others;
          auto stepOf = [&](const BasicBlock *header) -> BMCState * {
            auto &blocked = retainedSteps[blockedStep];
            if (blocked->transition.goals.contains(header))
              return blocked.get();
            // A loop before the blocked one, whose own step may not have run
            // yet. Only its transition is of use here.
            for (size_t j = 0; j < stepHeaders.size(); ++j)
              if (stepHeaders[j] == header && calls.firstPath(*header).empty()) {
                auto assumed = stepCandidates[j];
                assumed.checks.clear();
                std::optional<StepInputs> unused;
                bool unavailable = false;
                if (auto held = inductiveStep(*fn, moduleCache, depth, others.emplace_back(),
                                              unavailable, assumed, {}, header, j, 0, nullptr, false,
                                              false, &unused, /*witnessReplay=*/false, {}, nullptr, 0,
                                              /*coveredEntry=*/false, /*walkOnly=*/true);
                    !held)
                  consumeError(held.takeError());
                return others.back().get();
              }
            return nullptr;
          };
          auto branches = learnBranchFacts(moduleCache, *samples[blockedStep],
                                           *retainedSteps[blockedStep], proposed, stepOf);
          llvm::erase_if(branches, atRetired);
          info() << "Branch fact learning time: " << branchTime.elapsed() << " ("
                 << branches.size() << " proposed)\n";
          for (auto &c : branches) {
            auto same = [&](const auto &known) {
              return known == c || vereda::analysis::sameAffineEquality(known, c);
            };
            if (llvm::any_of(extra, same) || llvm::any_of(stepCandidates[blockedStep].list, same))
              continue;
            info() << "Loop invariant candidate " << c.describe(candidateSlots) << "\n";
            extra.push_back(std::move(c));
          }
        }
        samples.clear();
        proposeToSteps(extra);
      }
      // The claims that hid a projection may have failed since.
      if (!retry && stepBlocked() && !projections.empty()) {
        auto released = takeProjections({});
        llvm::erase_if(released, atRetired);
        for (const auto &c : released)
          info() << "Loop invariant candidate " << c.describe(candidateSlots) << "\n";
        proposeToSteps(released);
      }
    } while (retry);
    if (stepsHold) {
      if (int r = exactBaseAt(k); r != BoundTooSmall)
        return r;
      workers.claim();
      info() << "Proved by k-induction at bound " << k << " (base case and inductive step)\n";
      std::vector<vereda::witness::LoopInvariant> invariants;
      // Without a retained base walk (as with --k-step above 1) there is no
      // reachability evidence, and the witness stays empty.
      if (witnessInfo && property == Property::UnreachCall && retained) {
        std::vector<vereda::walker::Candidates> witnessReplays;
        vereda::analysis::WitnessProposals proposals;
        // A proof with candidates already supplies witness evidence. Only
        // supplement it with missing congruences: retaining a full-width phi
        // can leave checked ranges without its previously exported low bits.
        // With no proof candidates, also try observed ranges as before.
        // Supply only this header's hypotheses in a fresh step: no replay
        // can rely on an unchecked claim at a preceding loop.
        for (size_t j = 0; j < stepHeaders.size(); ++j) {
          if (retired[j])
            continue;
          bool hasProofCandidates = !candidates.list.empty() || !stepCandidates[j].list.empty();
          vereda::walker::Candidates replay;
          for (const auto &[header, ranges] : retained->witnessRanges) {
            if (stepHeaders[j] && header != stepHeaders[j])
              continue;
            for (auto &c : proposals.collect(*header, ranges, hasProofCandidates))
              replay.list.push_back(std::move(c));
          }
          if (replay.list.empty())
            continue;
          if (hasProofCandidates && llvm::all_of(replay.list, [&](const auto &c) {
                return llvm::any_of(stepCandidates, [&](const auto &cs) {
                  return is_contained(cs.list, c);
                });
              }))
            continue;
          // Keep the entire congruence closure, including any existing claims:
          // this independent replay must check its own supporting hypotheses.
          for (const auto &c : replay.list)
            info() << "Witness candidate " << c.describe(candidateSlots) << "\n";
          // As the step above, the claims must hold on every call path
          // under the same hypotheses; one dropped on a later path voids
          // the earlier paths, so walk them all again without it.
          std::unique_ptr<BMCState> fresh;
          bool unavailable = false, holds = false;
          for (auto before = replay.list;; before = replay.list) {
            auto path = firstPaths[j];
            size_t invocation = 0;
            do {
              fresh.reset();
              auto result = inductiveStep(*fn, moduleCache, depth, fresh, unavailable, replay, path,
                                          stepHeaders[j], j, ++invocation, nullptr, false, false,
                                          nullptr, /*witnessReplay=*/true);
              holds = result && *result;
              if (!result)
                consumeError(result.takeError());
            } while (holds && !path.empty() && calls.next(path));
            if (!holds || firstPaths[j].empty() || replay.list == before)
              break;
          }
          if (holds)
            witnessReplays.push_back(std::move(replay));
        }
        vereda::analysis::WitnessDeclarations declarationEvidence(witnessDeclarations);
        vereda::analysis::SourceInvariantCache cache;
        // Either proof still needs a feasible base visit. A sequential
        // step can reach a header the base walk has not yet reached.
        std::vector<const vereda::analysis::Candidate *> checked;
        // Boxes may have proved the base without a solver query.
        // Obtain positive evidence from a fresh, exact prefix first. It can
        // miss a later visit, so retain the full query as a fallback.
        std::optional<std::unique_ptr<BMCState>> prefix;
        auto reached = [&](const BasicBlock *header) {
          auto it = witnessReached.find(header);
          if (it == witnessReached.end()) {
            if (retained->boxedBaseProof && !prefix)
              prefix = witnessPrefix(*fn);
            bool early = prefix && *prefix && (*prefix)->reachedHeader(header);
            it = witnessReached.emplace(header, early || retained->reachedHeader(header)).first;
          }
          return it->second;
        };
        auto emit = [&](const auto &candidate) {
          if (auto source = vereda::analysis::sourceInvariant(
                  candidate, declarationEvidence, &witnessBits, &cache))
            invariants.push_back({source->first, source->second});
        };
        // Retirement clears step evidence. The all-visits proof is indexed
        // by the original base list, while the surviving list is shared by
        // all steps and may have lost or reordered candidates.
        for (size_t n = 0; n < candidates.list.size(); ++n)
          if (retiredBaseHolds[n] && is_contained(stepCandidates.front().list, candidates.list[n]) &&
              reached(candidates.list[n].header))
            emit(candidates.list[n]);
        // Each step-proved candidate needs both discharged step obligations.
        auto collect = [&](const auto &cs) {
          for (size_t n = 0; n < cs.list.size() && n < cs.evidence.size(); ++n)
            if (cs.evidence[n].entryChecked && cs.evidence[n].stepChecked &&
                reached(cs.list[n].header)) {
              checked.push_back(&cs.list[n]);
              emit(cs.list[n]);
            }
        };
        for (const auto &cs : stepCandidates)
          collect(cs);
        for (const auto &cs : witnessReplays)
          collect(cs);
        for (const auto &derived : vereda::analysis::carriedInvariants(checked))
          emit(derived);
        using SourcePoint = std::tuple<std::string, unsigned, unsigned>;
        DenseMap<Function *, std::map<SourcePoint, unsigned>> locations;
        for (const auto &source : sourceCongruences) {
          auto *header = dyn_cast_or_null<BasicBlock>(static_cast<Value *>(source.header));
          if (!header)
            continue;
          auto &loops = cache.loops.get(*header->getParent()).loops;
          auto *loop = loops.getLoopFor(header);
          if (!loop || loop->getHeader() != header || !loop->getStartLoc())
            continue;
          auto loc = vereda::ir::location(loop->getStartLoc(), header->getParent()->getName());
          auto [it, fresh] = locations.try_emplace(header->getParent());
          if (fresh)
            for (Loop *other : loops.getLoopsInPreorder()) {
              auto point = other->getStartLoc();
              if (!point || point.getInlinedAt())
                continue;
              auto at = vereda::ir::location(point, header->getParent()->getName());
              ++it->second[{at.file, at.line, at.col}];
            }
          bool unique = it->second[{loc.file, loc.line, loc.col}] == 1;
          if (loc.file == source.location.file && loc.line == source.location.line &&
              loc.col == source.location.col && loc.function == source.location.function &&
              !loop->getStartLoc().getInlinedAt() && unique && reached(header))
            invariants.push_back({source.location, source.expression});
        }
      }
      // Only the complete proof discharges every program property. The
      // table excludes internal hypotheses and open base unwinding cuts.
      if (candidates.properties && incomplete.empty())
        reportProperties(proofProperties.list, std::vector<vereda::solver::Status>(
            proofProperties.list.size(), vereda::solver::Status::Holds));
      return finish(successful(invariants));
    }
    if (checkedCandidate && addFalse(k))
      return finish(1);
  }
  if (dumpSMTOnly) {
    info() << "Stopped at bound " << walked << " (--max-k-step " << maxKStep
           << ") with loops still open\n";
    return finish(0);
  }
  // A failure only the exact order allows stays hidden while bounds defer.
  if (int r = exactBaseAt(walked); r != BoundTooSmall)
    return r;
  return finish(unknown("no verdict up to bound " + std::to_string(maxKStep)));
}

int main(int argc, char **argv) {
  // Out of memory ends the run wherever an allocation fails. A std::bad_alloc
  // thrown in the solver would not: camada turns it into an unknown answer,
  // and the next query runs on a solver left half updated and crashes.
  // operator new calls the new-handler, but Bitwuzla allocates its nodes with
  // calloc and throws std::bad_alloc itself (#384); mimalloc's error hook sees
  // that failure first. In a build with glibc's malloc, the catch takes a
  // std::bad_alloc that escapes the solver, and encode::checked throws again
  // one that camada turned into an unknown answer (#399).
  std::set_new_handler(outOfMemory);
  // LLVM's own allocation checks (report_bad_alloc_error) print "LLVM ERROR:
  // out of memory" and abort unless a handler is installed (#480).
  install_bad_alloc_error_handler([](void *, const char *, bool) { outOfMemory(); });
#ifdef VEREDA_MIMALLOC
  mi_register_error([](int err, void *) {
    if (err == ENOMEM)
      outOfMemory();
  }, nullptr);
#endif
  try {
    return finish(run(argc, argv));
  } catch (const std::bad_alloc &) {
    outOfMemory();
  } catch (const vereda::Unsupported &e) { // a solver abort (solver::throwOnAbort)
    return finish(unknown(e.what()));
  }
}
