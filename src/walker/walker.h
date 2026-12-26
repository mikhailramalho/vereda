// Stage walker: symbolic execution over the rolled IR. Loops are unrolled on
// the fly and calls are walked in their own frame; nothing is copied.
#pragma once
#include "analysis/candidates.h"
#include "checks/checks.h"
#include "encode/encoder.h"
#include "memory/memory.h"
#include "walker/trace.h"
#include <llvm/IR/Function.h>
#include <llvm/Support/Error.h>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

namespace llvm { class APFloat; class CallInst; class ConstantInt; class CallBase; class DominatorTree; class LoopInfo; }
namespace vereda::analysis { class Loops; }

namespace vereda::walker {

// Which failures count: every check, or only those of one SV-COMP
// property. A failure that does not count ends its path, as the abort it is.
enum class Property {
  All,
  NoDataRace,
  UnreachCall, // a call to reach_error, whose body is not walked
  NoOverflow,  // a clang sanitizer check
  ValidFree,   // a free of a pointer no allocator returned, or already freed
  // valid-memsafety, as far as Vereda checks it: an invalid free, an invalid
  // dereference, and, where the program ends as for valid-memcleanup, a live
  // heap object no pointer points to (valid-memtrack).
  ValidMemSafety,
  // valid-memcleanup: a heap object not freed where the program ends, at
  // the entry function's return, at exit, _Exit or abort, or at a failed
  // assert.
  ValidMemCleanup,
  // No failure: a path ends only by ending the run, and the unwinding and
  // recursion checks say whether the bound left some run unfinished.
  Termination,
};

// Source properties encountered across the base and step walks. Keep
// their normal claim identities, without retaining solver terms.
struct ProofProperties {
  std::set<std::pair<const void *, const void *>> seen;
  checks::Checks list;
};

// The base walk's or inductive step's loop-header candidates (analysis/candidates.h). The
// walk records in checks, by position in list, the index of each one's
// check; SIZE_MAX for one it did not check. Evidence distinguishes the entry
// obligation from the step obligation when exporting proved candidates.
struct Candidates {
  using EntryBound = std::pair<const llvm::BasicBlock *, const llvm::GlobalVariable *>;
  std::vector<analysis::Candidate> list;
  std::vector<size_t> checks;
  struct Evidence {
    bool entryChecked = false;
    bool stepChecked = false;
  };
  std::vector<Evidence> evidence;
  // Refined inner headers have their own proposals and rejection history.
  std::vector<analysis::Candidate> innerBounds;
  std::vector<size_t> innerChecks;
  std::set<const llvm::GlobalVariable *> entryGlobals;
  std::set<EntryBound> rejectedEntryBounds;
  // Ids of candidates in list whose step checks all held in an earlier walk
  // of the same step whose transition and candidate list were the same and
  // whose hypotheses were weaker. The step assumes them without checking.
  std::set<uint64_t> preserved;
  std::vector<const llvm::BasicBlock *> boundHeaders;
  std::vector<const llvm::BasicBlock *> comparisonHeaders;
  std::vector<const llvm::BasicBlock *> relationalHeaders;
  std::vector<const llvm::BasicBlock *> relationalOuterHeaders;
  // The headers at which the walk evaluated list, checked or assumed. Its
  // formula reads no other candidate of list.
  std::vector<const llvm::BasicBlock *> headers;
  // One concrete, unguarded base-header observation. Only exact constants
  // are copied; no symbolic term outlives its owning base state.
  std::map<const llvm::BasicBlock *, analysis::CandidateValues> entryValues;
  struct BaseVisit {
    encode::Term guard;
    std::map<const llvm::Value *, encode::Term> values;
  };
  // Last base visit, consumed by the initiation check on the same base solver.
  std::map<const llvm::BasicBlock *, std::vector<BaseVisit>> baseVisits;
  // Keep the first arrival as well: the latest one can satisfy a proposal
  // that already failed at entry, especially behind a symbolic branch.
  std::map<const llvm::BasicBlock *, std::vector<BaseVisit>> firstBaseVisits;
  // Disabled once the one-shot producer has consumed the observations.
  bool observeBaseHeaders = true;
  ProofProperties *properties = nullptr;
};

// Guarded operands of a depth-one step. The arbitrary header and any
// preceding loops supply hypotheses. The back edge supplies the goals.
struct CandidateTransition {
  using Visits = std::map<const llvm::BasicBlock *, std::vector<Candidates::BaseVisit>>;
  Visits hypotheses, goals;
  encode::Term violation; // Error condition at the arbitrary depth-one header.
  std::map<const llvm::BasicBlock *, analysis::CandidateValues> entryValues;
  // Extending a step cannot recover a missing transition in its first
  // hypothesis. A new candidate list invalidates this record with the step.
  bool missingHistory = false;
  // While the one-shot producer is pending, also remember depth-one
  // hypothesis operands with no existing claims, including inner headers.
  struct Sample : Candidates::BaseVisit {
    memory::CellMap known;
  };
  std::optional<std::map<const llvm::BasicBlock *, std::vector<Sample>>> samples;
};

// Encode an extra candidate's violation on a recorded header visit.
// Missing operands or unsupported guards leave it for the ordinary step.
std::optional<encode::Term> candidateViolationAt(const analysis::Candidate &candidate,
                                               const Candidates::BaseVisit &visit,
                                               encode::Terms &terms);

// A heap join can lose an input value fixed on one incoming path.
// Remember each proposal once for the lifetime of this symbolic base.
struct CleanupInputs {
  std::vector<llvm::CallInst *> sites;
  std::set<std::pair<llvm::CallInst *, uint64_t>> seen;
  std::vector<std::pair<llvm::CallInst *, llvm::ConstantInt *>> values;
};

// A cursor for one private replay. Each policy borrows the candidate's
// values for the duration of the walk. Copies advance independently.
struct InputProbe {
  using Input = std::pair<llvm::CallInst *, llvm::ConstantInt *>;
  struct Closure {
    llvm::ArrayRef<Input> inputs;
    llvm::ArrayRef<std::pair<llvm::Instruction *, llvm::BasicBlock *>> edges;
    size_t nextEdge = 0;
  };
  struct Continuation {
    const llvm::BasicBlock *header;
    std::optional<llvm::ArrayRef<Input>> inputs;
  };
  struct Leak {
    Input input;
    // For the residual walk exclude [input.second, last] instead of
    // substituting a singleton. Both endpoints are unsigned.
    llvm::ConstantInt *last = nullptr;
    bool consumed = false;
    enum { Unchecked, Prefix, Complete } coverage = Unchecked;
  };
  struct Proposal {
    const llvm::APFloat &value;
    const llvm::DenseMap<const llvm::CallBase *, const llvm::ConstantFP *> *sites = nullptr;
    bool used = false;
  };
  std::variant<Closure, Leak, Proposal, Continuation> policy;

  // Return null for an unrestricted input. Reject a divergent exact replay.
  llvm::Constant *next(llvm::CallBase &call);
  const Continuation *continuation() const {
    return std::get_if<Continuation>(&policy);
  }
  Closure *route() {
    auto *path = std::get_if<Closure>(&policy);
    return path && !path->edges.empty() ? path : nullptr;
  }
};

class ModuleCache;

struct Options {

  unsigned unwind = 0;             // loop iterations and recursion depth; 0 = until unreachable
  bool unwindingAssertions = true; // check the bound instead of assuming it
  bool forceMallocSuccess = false; // malloc never returns null
  Property property = Property::All;
  // An "Unwinding loop" line the first time a loop reaches each iteration,
  // and past iteration 1024 only at powers of two, so that a loop walked
  // again or a long loop does not flood the output (#383). Off under
  // --incremental-bmc, whose walks repeat every iteration at each bound.
  bool showIterations = true;
  // The loops analysis/loops.h accepts are replaced by their effect, both
  // those with a store (ESBMC's default) and those that only check or count
  // (its --summarize-array-loops).
  bool summarise = true;
  // A violation witness is asked for. It needs a waypoint per nondet value,
  // which a summarised iteration gives for one index only, so loops that
  // call nondet are unrolled.
  bool witness = false;
  // A write into a string literal or an object defined const, and an
  // invalid free, are violations, as ESBMC's pointer check has them (off
  // with --ub-pointer-check=false).
  bool pointerCheck = true;
  // Report stack objects above PTRDIFF_MAX, unless --vla-size-check=false.
  bool vlaSizeCheck = true;
  bool assertions = true; // user assertions, independent of unwinding and pointer checks
  bool multiProperty = false; // keep exploring after predicate assertion failures
  bool uninitCheck = false;   // check reads of uninitialised local/heap memory
  // Maximum SCEV constant max backedge-taken count for which a non-summarised
  // loop unrolls to completion in one walk (and skips per-iteration solver
  // feasibility queries), 0 when explicit --unwind N is active. Under
  // incremental BMC it caps the shared formula-growth allowance together
  // with foldedTermBudget.
  unsigned maxBoundedUnroll = 0;
  // --unwindsetname: the bound of some loops, by function and loop number,
  // in place of unwind.
  std::map<std::pair<std::string, unsigned>, unsigned> loopBounds;
  // A #pragma unroll bounds its loop. Off under --incremental-bmc, whose
  // bound grows from walk to walk and a fixed one would never let it end.
  bool pragmaBounds = true;
  // Add leak checking to Property::All; properties otherwise select their checks.
  bool memoryLeakCheck = false;
  bool noReachableMemoryLeak = false;
  // Report a scanf or fscanf string of no width, which some input makes
  // overflow, unless --unlimited-scanf-check=false.
  bool unlimitedScanfCheck = true;
  // Prove the step from an arbitrary header: assume k iterations, check one.
  unsigned induction = 0;
  // Remove repeated states from the arbitrary-header step when the
  // recurrent-state audit can account for every mutable live-in.
  bool simplePath = false;
  // Select a loop for a sequential-loop step; null keeps the single-loop mode.
  const llvm::BasicBlock *inductionHeader = nullptr;
  // The base case checked the selected loop's first k visits and all their exits.
  bool coveredEntry = false;
  // Loops the base case finished at every invocation, each with the bound
  // that finished it. A sequential step unrolls them within that bound.
  const std::map<const llvm::BasicBlock *, unsigned> *finishedBounds = nullptr;
  // Select a sequential invocation by its calls, innermost first.
  std::vector<const llvm::CallBase *> inductionPath;
  // Inner loops whose reachable checked cut requested a transition instead.
  std::vector<const llvm::BasicBlock *> abstractInner;
  // Transitions whose inconclusive obligations requested checked hypotheses.
  std::vector<const llvm::BasicBlock *> candidateInner;
  // Use a checked prefix and k back-edge hypotheses at abstract inner headers.
  bool inductInner = false;
  // Set when a refutation-only walk omitted any induction obligations.
  bool *partialInner = nullptr;
  // Set when a step introduces an arbitrary loop state.
  bool *arbitraryHeader = nullptr;
  // Permit proof-only overapproximations in the sequential base. A walk
  // using one must be discarded unless it proves all program obligations.
  bool *boundedReduction = nullptr;
  // A reached arbitrary header below its snapshot can motivate a bound.
  std::vector<std::pair<const llvm::GlobalVariable *, encode::Term>> *entryProbes = nullptr;
  // Local proof obligations belong to this solver, including on resume.
  std::map<size_t, Candidates::EntryBound> *entryChecks = nullptr;
  // Check indices and headers of inner unwinding obligations in this walk.
  std::vector<std::pair<size_t, const llvm::BasicBlock *>> *innerCuts = nullptr;
  // Header candidates: checked without assumptions at every base visit,
  // or checked/assumed by the inductive step. None outside k-induction.
  Candidates *candidates = nullptr;
  CandidateTransition *candidateTransition = nullptr;
  // Repeated states in an arithmetic-ineligible original graph are only
  // requests for a checked proof, never NonTermination claims.
  std::vector<encode::Term> *checkedLassoCandidates = nullptr;
  bool *checkedLassoIncomplete = nullptr;
  // Only consumed by a private non-termination replay.
  llvm::ArrayRef<uint64_t> cycleInputs;
  InputProbe *inputProbe = nullptr;
  // Inputs available at a competing cut. Only a model of that cut can
  // propose a continuation. It never changes the retained symbolic walk.
  struct Continuation {
    struct Input {
      llvm::CallInst *site;
      encode::Term guard, value;
    };
    std::vector<Input> inputs;
    std::map<const llvm::BasicBlock *, size_t> cuts;
  };
  Continuation *continuation = nullptr;
  CleanupInputs *cleanupInputs = nullptr;

  // Range observations for witness proposals and entry guards for provenance.
  analysis::WitnessRanges *witnessRanges = nullptr;
  std::map<const llvm::BasicBlock *, encode::Term> *reachedHeaders = nullptr;
  // Reached loop cuts with no remaining body arrival. Retained with the base prefix.
  std::set<const llvm::BasicBlock *> *finishedLoops = nullptr;
  // Why the walk left a check it could not make exactly (a string read past
  // the bytes it searches, or through a choice of too many objects), the
  // first time: a run that finds no violation then ends UNKNOWN. Without
  // it, such a walk throws Unsupported.
  std::string *incomplete = nullptr;
  // The driver's next doubled bound on its existing incremental schedule,
  // or zero if no later configured bound remains. A proven-finite tail may
  // finish in this step when its remaining header visits fit that window.
  std::function<unsigned(unsigned)> nextBound;
  // Set only after the schedule encoding and semantic admission checks finish.
  bool *allSchedules = nullptr;
  // Permit a counterexample-only search after an admission failure. A
  // nonempty reason means the driver must discard any other result.
  std::string *partialSchedule = nullptr;
  bool deadlockCheck = false;
  bool dataRaceCheck = false;
  // Explore only executions before their first spawn; never certify safety.
  bool sequentialThreadPrefix = false;
  // Maximum shared nonconstant work for folded extensions; zero disables it.
  unsigned foldedTermBudget = 1024;
  // An exhausted induction graph cannot justify a proof or a deeper retry.
  std::string *inductionStorageStop = nullptr;
  ModuleCache *moduleCache = nullptr;
  bool userAddresses = false; // objects lie in the lower half of the address space
  // Refuse a reached call that may call back into the program, where a loop
  // the walk does not see may run forever (analysis::mayCallBack).
  bool refuseCallbacks = false;
};

// Shared by sequential walks of one immutable IR module. Clear before
// discarding the module or editing its IR. Each walk still owns its solver,
// encoder, memory, visit history and retry decisions.
class ModuleCache {
public:
  struct Facts;
  ModuleCache();
  ~ModuleCache();
  void clear();
  Facts &get(const llvm::Module &m, const llvm::Function *entry, const Options &opts,
             bool threads);

private:
  using Key = std::tuple<const llvm::Function *, Property, bool, bool, bool, bool, bool>;
  std::map<Key, std::unique_ptr<Facts>> entries;
};

// Incoming calls outside loop bodies. Enumerate paths lazily so a chain of
// wrappers with two calls each needs no expanded graph or solver per path.
struct InductionCalls {
  using Path = std::vector<const llvm::CallBase *>;
  std::map<const llvm::Function *, Path> incoming;
  // Empty when every function on the path has just one direct use. Count
  // loop-body and non-call uses too before treating an invocation as unique.
  Path firstPath(const llvm::BasicBlock &header) const;
  bool next(Path &path) const;
};

// Headers of reachable outer loops, in a stable order. The induction walk audits shape
// and calls before using them. An empty list selects the existing single-loop mode.
std::vector<const llvm::BasicBlock *> inductionHeaders(llvm::Function &entry,
                                                       InductionCalls *calls = nullptr);

// Walks entry and everything it calls, binding values in the encoder and
// appending checks and trace steps. Returns an error for IR it cannot
// handle yet.
llvm::Error walk(llvm::Function &entry, const Options &opts, encode::Encoder &enc,
                 memory::Memory &mem, checks::Checks &checks, Trace &trace);

// One pass through a loop's body from any state at its header (plan, §4.5
// choice 4; survey 2026-11-27-loop-transition-relation). The post-state is
// built from the pre-state's symbols, so next with post = f(pre) is the
// relation.
struct Transition {
  // Header phis in order. Memory outside the complete header may-write
  // set keeps its entry value; written bytes retain arbitrary provenance.
  std::vector<encode::Term> pre;
  memory::State preMem;
  // Where the iteration takes a back edge, and the phis and memory there.
  encode::Term next;
  std::vector<encode::Term> post;
  memory::State postMem;
  // The checks the iteration raised: an index into checks, and what
  // violates it in this iteration.
  std::vector<std::pair<size_t, encode::Term>> checks;
};

// CFG metadata for repeated scalar proof walks of one unchanged function.
// The supplied analyses must be alive during every walk using this cache.
class TransitionAnalysis;
std::shared_ptr<TransitionAnalysis> transitionAnalysis(
    llvm::Function &f, llvm::DominatorTree &dt, llvm::LoopInfo &li, analysis::Loops &loops);

// Walks entry as walk() does, but each time the walk reaches the loop headed
// by header, walks one iteration of it as a Transition instead of unrolling
// it, appends that to out, and goes on after the loop from the iteration's
// exits, which over-approximate every way out of the loop. The safety step
// supplies the same header write set, provenance havoc and pointer choices.
// Only ranking supplies pure helpers, audited for deterministic integer
// returns with no side effects, blocking paths or nondeterministic calls.
llvm::Error transitions(llvm::Function &entry, const llvm::BasicBlock &header,
                        const Options &opts, encode::Encoder &enc, memory::Memory &mem,
                        checks::Checks &checks, Trace &trace, std::vector<Transition> &out,
                        TransitionAnalysis *analysis = nullptr,
                        llvm::ArrayRef<llvm::Function *> pure = {});

// A prefix-free transition for the ranking prover. Integer
// inputs defined outside it are fresh roots, including enclosing-loop phis;
// total scalar SSA identities between those roots are retained. With
// entryGuards, genuine dominating edges outside every loop also constrain
// those same roots. The client must then audit the entire function as total
// integer SSA and require a top-level loop. It must always audit the body as
// scalar code with fixed memory roots and acyclic helpers (ranking.cpp).
// A byteBase must be invariant with unobservable identity, disjoint from
// any other accessed object. Its contents and starting offset are arbitrary.
// Append fixed integer reads to the pre/post vectors. Inner loops are
// overapproximated by their arbitrary final iteration, never by truncation.
llvm::Error scalarLoopTransition(const llvm::BasicBlock &header, const Options &opts,
    encode::Encoder &enc, memory::Memory &mem, checks::Checks &checks,
    Trace &trace, std::vector<Transition> &out, bool entryGuards = false,
    TransitionAnalysis *analysis = nullptr, const llvm::Value *byteBase = nullptr);

// Keeps a prefix stopped at the first loop or recursive call the bound cuts,
// in the entry function or a callee, at any nesting depth, and rolls back the
// suffix walked after it between bounds. A base walk starts afresh
// when that suffix adds global solver constraints, or when the first cut could
// not be saved (inside an array loop summary, say).
// In induction mode the checkpoint scopes the checked iteration's constraints. The
// next bound replays it as a hypothesis and retains the arbitrary-state prefix.
class Incremental {
public:
  Incremental(llvm::Function &entry, const Options &opts, encode::Encoder &enc,
              memory::Memory &mem, checks::Checks &checks, Trace &trace);
  ~Incremental();
  // Bounds must not decrease while the walk is resumable. An inconclusive
  // walk may resume at the same bound after candidate lists change.
  // Report the iteration before folding beyond the ordinary unwind bound.
  // Report a covered load before introducing an independent historical
  // value. Both callbacks are borrowed only for this advance, even on resume.
  llvm::Error advance(unsigned bound, llvm::function_ref<void(unsigned)> onFold = {},
                      llvm::function_ref<void(const llvm::Instruction *)> onHistory = {});
  bool resumable() const;
  // The only open path in this base walk is a cut at or beyond this visit.
  bool coversEntry(const llvm::BasicBlock *header, unsigned depth) const;
  // After an exact UNSAT proof for this guarded program check, omit its
  // unchanged prefix from the next bound. Keep the slot and trace intact.
  void dischargeProgramCheck(size_t index);
  // The saved loop test continued on every path reaching its header.
  bool foldedContinuation() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl;
};

} // namespace vereda::walker
