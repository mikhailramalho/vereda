# Finished loops and capped inductive steps (#1218)

The driver proves each entry loop either by retired base-case unrolling
or by a holding inductive step. Finishing a loop is necessary but not sufficient
for retirement: every other top-level loop whose header can reach it through
the entry CFG must already be retired. The driver computes this relation once
and retires eligible loops to a fixed point, independently of LoopInfo order.
Earlier loops in a sequential step keep the
existing arbitrary-state transition abstraction. No entry-unrolling mechanism
or change to a single loop's induction semantics was added.

## Completion evidence

The base case extends its existing solver report with loop identities, stored
as opaque pointers in checks::Check to preserve layering. For a header, every
created unwinding claim must have status Holds. A SAT or NotChecked claim
prevents completion; absence alone supplies no evidence. Solver-unknown still
ends the run as before.

A constant-false cut sometimes creates no claim at all. The walker therefore
also records completed headers through an optional Options output set. At a
reached cut, a false guard or no body/back-edge arrival records completion.
The empty-header case requires a positive iteration at the current cut bound:
an unvisited loop at iteration zero never counts. The set stays with the
retained base prefix across incremental resumes. The driver consumes this
output only for entry-function top-level stepHeaders, which are entered once.
Any SAT or NotChecked claim overrides the walk's completion marker.

## Scheduling and candidates

The later #1224 change described in
[finished-loop-candidates](2026-12-09-finished-loop-candidates.md) supersedes
the blanket candidate removal below: completely base-checked candidates
can remain available after retirement.

When a loop retires, its candidates are removed from every step's list,
check indices and evidence are cleared, and retained steps and cached results
are invalidated.
This matters because transition assumes earlier loops' candidates: after
retirement their own steps no longer justify those assumptions. Candidate
rejection by a remaining step continues to propagate to all steps and restart
the round, also invalidating cached results.

The step depth is d = min(k, --max-inductive-step). Both existing walker bounds
use d. Each loop's result is solved again only when d grows, a loop retires,
or the candidate list changes. Otherwise the cached result stands, including
an inconclusive result, while reachable base checking continues. The cap's
default remains UINT_MAX, so the default depth is k as before. A cap of zero
continues to disable inductive proofs. If every entry loop retires, the base
case supplies the verdict; retirement alone cannot discharge an open
recursion obligation. A false regression checks this case.

## Proof argument

The single-loop argument is unchanged: the reachable base case supplies the
initial iterations, and the arbitrary-state step assumes checks in preceding
iterations and proves the next iteration and its exits. Together they cover
every reachable iteration and suffix. The single-loop path still uses the
existing walker mode and proof log.

For several loops, base bound k >= d covers retired loops by unrolling,
code between loops up to the first unfinished loop, and the initial d
iterations of unfinished loops it reaches. Retirement is justified inductively
over the CFG predecessor relation: all loops that can lead into a retiring
loop have already been completely covered by base unrolling. The base case
therefore covers every arrival at that loop's header, and the finished-cut
evidence covers its remaining iterations. No unfinished predecessor can hide
a later arrival. Branches without predecessor loops are already covered from
entry. Every loop not retired must retain a holding step under the current
common candidate list. The existing sequential step checks its early iterations
from the over-approximated arrival, its arbitrary-state induction obligation,
and its exits. These obligations supply coverage where the reachable base
walk has been truncated. Candidate removal on retirement ensures that no
remaining step assumes an invariant whose supporting step was removed.

If an unfinished loop precedes a finished loop, the later loop cannot retire.
Its step remains necessary, since the base has seen only early exits from the
predecessor and the predecessor's sequential step discards paths into later
loops. This is demonstrated by kinduction_finished_predecessor_false.c: an
unbounded loop increments x, then a two-iteration loop checks x <= 10. Without
the predecessor rule the patch incorrectly reported SUCCESSFUL at bound 3;
a native execution with 28 increments violates the check. The three-loop
regression adds a bounded 200-iteration prefix and a check broken only after
more than 210 iterations of the middle loop. The prefix can retire; the last
loop retains its failing step, and base checking continues to the violation.

The predecessor relation uses CFG reachability, including paths past loop
exits, rather than the position of headers in stepHeaders. The fixed-point
pass handles multiple newly eligible loops in either LoopInfo order. The
change stays in the driver plus small walker completion/claim outputs; no
sequential-step walking semantics were changed.

## Validation

Eight C regressions run in 32 and 64 bits, including the original safe
reproducer, three original false variants, a single-loop log/verdict test,
two ordering regressions, and a recursion-obligation regression. All 16
guarded runs pass. The two-loop reproducer from #1218 also passes in both
bitnesses at bound 201 with cap 3. Single-loop default and capped logs match
the original driver in both bitnesses after normalizing times, peak memory,
and temporary input paths. The original driver was linked against the same
library with the new optional outputs disabled.

All eight programs were run natively with clang ASan/UBSan and a verifier
builtin driver for seeds 0 and 1. The driver uses 28 nondeterministic loop
iterations, or 220 for the three-loop test. Safe executions return normally;
every false program has a violating execution. No ASan/UBSan diagnostics
occurred. Leak detection was disabled because the environment runs under
ptrace. These are execution checks, not exhaustive native proofs.

Final vereda suite: 3,603 passed, 5 skipped, 0 failed out of 3,608.
The k-induction subset has 174 passed, 205 skipped, 0 failed out of 379.
One skip hit the 300-second limit (is_pointer_invariant_list); the other
204 are existing test-mode skips. Vereda had no timeout skips.
No performance measurements were made yet.

Follow-up issues: #1224 is addressed in the companion finished-loop-candidates survey;
its remaining follow-ups are listed there.
