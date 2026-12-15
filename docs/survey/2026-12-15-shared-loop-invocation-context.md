# Shared loop invocation contexts and finite base cuts

Issue #1729 follows the call-path proof in #1134 and PR #1710. This change
implements the mixed-context and finite-cut fixes. The exponential number
of repeated-wrapper proof paths remains an architectural gap; the design
below records the separate mechanism needed to address it. No proof check
has been removed, and no time or resource observation selects a proof rule.

## One header, two invocation roles

The refusal arose from assigning a static LoopInfo header to both the set
of sequential targets and the set of inner loops. The latter set describes
possible calls, not the role of the current activation. Removing the refusal
without changing the dispatch would treat some sequential calls as bounded
inner unrollings, or select a nested activation as the outer induction target.

The walker now derives the role from the active call stack. A local subloop
is inner. An outer header in a callee is inner precisely when an active
caller is suspended at a call instruction in a local loop. Inspecting all
callers preserves the enclosing context through loop-free wrappers. Returns
remove those callers, so a later sequential call to the same header regains
its sequential role. Selection of the induction target additionally requires
an outside invocation and the complete selected call path.

All execution-time consumers use this distinction: selecting the target,
transitioning preceding sequential loops, checked inner unrolling, inner
transition substitution, recording cuts, bounded inner unrolling, summaries,
endless-loop handling, and the partial-inner refutation probe. The static
inner set remains for structural discovery and conservative checkpoint
eligibility. The structural audit memoizes the two contexts, outside and
inside, rather than retaining the numeric nesting depth; its decisions only
depend on whether that depth is zero. Recursion is still rejected before
the memoized context lookup.

A single outside path is retained when uniqueness is not certified. Its
function may have additional
incoming calls from loop bodies, absent from the sequential incoming-edge
graph. Treating the empty path as that unique outside call would select the
nested invocations as well, and the old entered-once audit would refuse it.
An empty path is still used when each function on the complete chain has
exactly one use and that use is a direct call. That structural certificate
establishes a single invocation and preserves retained-step reuse. Counting
all uses, rather than just outside incoming edges, distinguishes this case
from a mixed-context callee. Other uses conservatively retain the path. The
entry function itself still has an empty path.

Candidates remain attached to static headers and must hold under the same
candidate list at every required invocation. A nested use of a shared header
retains its checked cuts and the existing independently checked transition
refinement. A sequential use retains the arrival prefix and arbitrary-header
step. Static candidate identity therefore does not certify an unchecked
nested activation, and an arbitrary-state countermodel still cannot report
a program failure.

## A finite bound does not replace a first step

The driver had a special early continue for repeated entries with a finite
SCEV cut reachable within the configured maximum base bound. It preceded
all induction attempts. With a bound of 100000 and a sufficiently large
maximum, it advanced the base without ever checking the step.

That shortcut is removed. The ordinary scheduler already gives an untried
configuration its step and can favor finite base progress after an
inconclusive settled step. Its existing exact encoding, candidate checks,
refinement, and final-bound opportunity are unchanged. The fixed-trip array
reduction still expects complete base unwinding, but no longer requires
that the verifier never attempt an inductive step.

## Repeated wrappers need compositional relations

The outside incoming-edge graph is compact, but `InductionCalls::next`
enumerates its root-to-header paths. Starting with the existing two-call
pair and adding four wrappers, each calling its predecessor twice, gives
64 distinct invocation obligations from two calls in main. Both binaries
discharge 64 holding depth-one steps. This is a count of required proof
contexts, not a timing measurement.

Neither a header-only cache nor a cache by immediate incoming call is a
sound replacement. The same immediate call can receive different arguments
from its wrapper's callers. Mutable globals, aliased storage, fresh nondet
choices, and checks in the callers' continuations can distinguish those
paths. Retaining the first successful step would lose the fourth-call
failure in the existing shared-header twin. Inlining all wrappers recreates
the exponential tree.

A general solution should represent the function relation as a shared DAG
with formal inputs, outputs, and a guarded failure result. Every call edge
instantiates that relation with its actual inputs. Multiple uses of a
relation must instantiate independent nondeterministic choices; common code
is not a license to equate dynamic choices. For induction, loop contracts
need checked initiation, preservation, safety, and exit relations. Keep these contracts in the inductive solver; the reachable base must
remain concrete, so an overapproximated contract exit cannot report a
spurious program failure. Candidate changes must invalidate every dependent
contract, including dependencies
read through other wrappers. Caller continuations must consume the exit
relation and retain their own checks.

The smallest useful first version should accept only acyclic functions
with integer arguments, integer or void returns, register state, and
direct calls. It should reject memory operations, allocation, pointers,
external state, exceptions and recursion rather than silently dropping their
effects. Parametric formulas for loop-free wrappers can be built once in
callee-first order. A universally checked loop contract can then be reused
at each call edge, while a call-specific initiation obligation establishes
its precondition. Inconclusive contracts must fall back to the existing
path proof, preserving answers it already obtains. This requires a new
function-contract representation and a composition path in the encoder and
walker; relaxing the static-header audit does not supply that mechanism.
The current change deliberately retains complete path enumeration.

## Validation

The new mixed-call twins use one outside call and nested calls through a
loop-free wrapper. The safe twin proves by induction at depth one. The
unsafe twin finishes a short inner call before reaching a later failing one;
only the reachable base reports FAILED. The finite-cut twins have repeated
calls and a constant 100000-trip loop carrying symbolic scalar state. The
safe twin now attempts and proves the step at depth one; its unsafe twin
retains its reachable failure. All four files have 32-bit and 64-bit runs.

Native sanitizer builds use Clang instrumentation with the installed ASan
and UBSan runtimes, and a native definition of the verifier nondeterministic
builtin returning one. All 64-bit executions agree with their verdicts and
produce no sanitizer report. Leak detection is disabled because the tracing
environment prevents LeakSanitizer operation; address and undefined behavior
instrumentation remain enabled. The 32-bit builds link successfully, but
the execution environment terminates every 32-bit executable with SIGSYS,
so their native behavior could not be validated here.

The fixed comparison sample contains 24 files at both widths, giving 48
configurations. Main returns 22 SUCCESSFUL, 16 FAILED, eight UNKNOWN, and two
runs without a verdict before the reproduction limit. The changed binary
returns 26 SUCCESSFUL, 16 FAILED, and six UNKNOWN. Every answered main case
keeps its answer, and every SUCCESSFUL or FAILED verdict agrees with the
case's permitted result. The four improvements are the mixed-context and
finite-cut safe twins at the two widths. The remaining UNKNOWN cases were
already bounded investigations permitting UNKNOWN.

The final focused CTest run reports 14 tests passed and zero failed: the
eight new runs and six existing retained-step regression runs. Both
label halves are additionally run with the prescribed six workers and
295-second kill limit. Final half results are recorded in the local report;
the halves hit the limit after 1486 and 1648 of 3254 cases respectively.
Three retained-step scheduling tests fail at both widths because retaining
a path for an actually unique invocation discarded its resumable solver.
The final uniqueness certificate restores the empty-path representation
for those invocations; the failing cases all pass when rerun after that correction.
An existing native sanitizer test also inherited a verifier address space
cap from the first runner; that test passes when rerun with the native
sanitizer exemption. A complete label pass is not claimed.

Follow-up issues: #1729 remains open for compositional integer function contracts across repeated wrappers; native sanitizer execution at 32 bits needs an environment that permits 32-bit system calls.
