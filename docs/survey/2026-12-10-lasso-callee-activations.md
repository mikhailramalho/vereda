# Repeated states in a callee activation (#1423)

The entry-only gate in `Walker::recurrentRegisters` prevented an otherwise
exact loop such as `spin(1)` from producing a non-termination claim. The
prepared-IR audit also refused every defined callee with a loop. The input
IR audit already followed and checked their bodies, but marked and normalized
only the entry function.

## State and admission

The input audit still starts at the entry and must accept its entire reachable
call graph before enabling any proof. It rejects recursion, partial or poison
arithmetic, unexplained memory, and calls with hidden state as before. Every
accepted function now receives the internal admission marker, and its multiple
back edges are joined before loop-simplify. The prepared-IR audit likewise
starts at the entry, but allows loops in defined callees. It remains cached
once per walker. A candidate remains the sole top-level loop in its own
function, without syntactically nested loops. Loops in callers and in called
functions are permitted: their traversals are ordinary checked execution.

A repeated-state snapshot is owned by `Frame::recurrent`, rather than by a
function or a call site. Each defined call creates a fresh frame; a returning
call destroys its snapshots. An incremental checkpoint copies the callee frame
and the suspended caller frames, including these snapshots. Replaying a cut
header keeps the existing visit number, so it cannot prove a zero-length cycle.
Neither consecutive calls at the same site nor calls at different sites can
combine visits into a claim.

At each call, capture the bound integer SSA registers and arguments of the
caller, together with its inherited suspended-caller registers. This includes
all live locals (and harmless dead registers); the audits exclude remaining
local memory. These terms, the callee arguments, and the loop-header phis form
the register tuple compared at header visits. The continuation and captured
caller registers are frozen until this activation returns. The callee's other
SSA live-ins are likewise invariant within this unnested loop and activation.

Globals are shared state, not frozen caller copies. Compare every byte stored
by the loop or any transitive callee, including initialization when requested.
All other global bytes retain their values: the audits admit only fixed
addresses in closed static integer objects and no lifetime changes. Thus the
existing selective byte comparison represents equality of the entire global
state, including globals the caller used before the call. Returning helper
calls discard their own registers but retain their global changes.

A satisfiable claim therefore identifies two distinct reachable visits to the
same header in the same activation with equal complete execution state and
continuation. Replay the finite intervening transitions and nondeterministic
choices indefinitely. No progress or fairness assumption is introduced.

Callee admission also requires a concrete prefix. `iterateRest` normally calls
`anyIteration` to replace a bounded caller loop's remaining iterations with an
overapproximation. Its independently fresh phis can violate a real invariant:
in the new abstract-prefix regression, the caller increments `i` and `x`
together, so `equal(i, x)` always returns, whereas arbitrary unequal arguments
make the callee spin. The first implementation incorrectly answered FALSE on
this example. Audited graphs now keep unrolling instead of using `iterateRest`,
and lasso admission excludes summary bodies, collected transitions and induction
walks. The regression remains UNKNOWN at bound five. The existing
`termination_scev_loop_skip_call_unknown` likewise keeps its bound-five UNKNOWN;
an abstract iteration is not a reachable prefix for a repeated-state proof.
This also prevents an abstract global value from escaping a skipped caller loop
and later entering a callee lasso. Exact loop summaries still supply their
proven effects, but their arbitrary body iteration cannot produce a lasso.

As in
the existing proof, source UB erased before LLVM emission is assumed absent;
no new operation is approximated to gain admission.

## Validation

Eight C regressions each run at 32 and 64 bits with unwind 12 and with incremental
BMC. A ninth runs at both widths with unwind five to test abstract-prefix
rejection. Before: the four spinning examples are UNKNOWN, the four terminating
examples are TRUE, and the abstract-prefix example is UNKNOWN. After: the
spinning examples are FALSE_TERMINATION, the terminating examples remain TRUE,
and the abstract-prefix example remains UNKNOWN. They cover a fixed integer argument, zero,
only the second call spinning, a chain with caller locals and a four-state
global cycle, a continue back edge, a loop ending through helper calls that
change a global, repeated finite calls, and calls inside a finite caller loop.
All nine were compiled and run natively with clang ASan and UBSan at O0. Terminating
cases exit zero with no diagnostic; spinning cases run until killed at one
second. The abstract-prefix test links a native nondet stub returning 100 and
terminates. Leak detection alone is disabled because LeakSanitizer cannot inspect
processes in this sandbox.

The benchmark scan reads termination verdicts and data models from task YAML,
then greps function bodies for a loop outside main in termination-* folders.
It finds eight expected-false candidates: one input-range-calls, one
input-range-control-flow, and six memory-linkedlists tasks. All eight ran with
30-second limits, incremental BMC, k-induction, and their termination property
file. Both binaries give zero FALSE, zero TRUE, one UNKNOWN and seven timeouts.
The arithmetic input-range example needs a cycle of billions of states; the
others retain indirect-call or pointer-state limitations. This change does not
shorten a cycle or introduce a different proof mechanism.

All 1,604 YAML termination tasks expected true, across the C collection, also
run against both binaries with five-second limits. Every changed verdict is
rerun with 30 seconds in both base/head and head/base order. The preserved
baseline binary has both library-model bitcode files beside it, matching the
head build. Before: 1,278 TRUE, 13 UNKNOWN, 313 timeouts. After: 1,275 TRUE, 13 UNKNOWN,
316 timeouts. Neither binary reports FALSE. Three changed tasks (seq-mthreaded
rekcba_ctm.3-1 and .3-2, argv-c antirez_redis_localtime) return TRUE in all
30-second reruns, in both orders. All 510 termination regression RUN lines
were also compared; only the four new spinning cases change, across their
12 RUN lines. Repeating those in both binary orders gives the same UNKNOWN
before and FALSE_TERMINATION after.
These loaded-machine runs measure verdicts, not performance improvements.

The full vereda suite passes both requested halves: 2,094 tests in 152.56 seconds
and 2,093 in 96.35 seconds, with zero failures and five existing known-bug skips
in total.

Over all 2,657 termination tasks (30 s each) the change gives the same answer as main on every one; its gain so far is the shapes its tests cover.

Follow-up issues: #1422 (signed and partial arithmetic in the cycle). Pointer and heap state, nested candidate loops and recursion stay outside this proof.
