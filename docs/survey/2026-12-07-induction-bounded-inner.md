# Outer induction with a bounded inner loop (#1106)

Recorded 2026-12-07.

The step admits one outer loop entered once and one inner loop with a SCEV
constant maximum backedge count. The outer loop may be in a callee entered
once. The inner loop may be in a function called from the outer body.
The call audit records enclosing loop depth, including through loop-free
helpers. A loop also called outside the outer body is refused.

The inner loop uses the ordinary bound k in every outer iteration.
Its unwinding checks stay checked, including in assumed outer iterations.
The outer header havoc already collects writes in nested blocks and direct
callees through analysis::loopWrites; its phis also become arbitrary.
Allocation, lifetime and provenance restrictions are unchanged.
Nested steps rebuild at each k because an outer checkpoint would retain
hypotheses with the old inner bound. Unnested steps retain their checkpoints.

The soundness argument was written before coding in scratch/soundness.md.
For a shortest violation after k outer iterations, the arbitrary outer
header covers the state k predecessors before the violating iteration.
Either an inner unwinding check is satisfiable first, or the checked outer
iteration contains the violation, including in its suffix and callers.
For a violation in the first k outer iterations, the base finds it unless
an inner loop is cut. In that case the step can start at the actual first
outer header and reproduce that cut as a checked check. Earlier hypotheses
hold by minimality. Thus a missed base violation makes the step satisfiable.

Abstracting the inner loop alone needs more work. A violation late in the
inner loop during outer iteration 1 may exceed the base bound, yet have
fewer than k preceding outer iterations. A checked abstract prefix would
be needed. Independently raising the step's inner bound has the same gap.

Ten new C regressions cover a nest in main and an outer loop in a callee
with its inner loop in another callee. Two safe programs prove at k = 3.
Eight false programs remain UNKNOWN: errors inside the inner loop during
the 201st outer iteration, in the outer body, after the nest, and in a long
inner loop during outer iteration 1. Each runs at 32 and 64 bits.
All ten run natively at 64 bits with ASan and UBSan: two exit normally and eight
reach the error builtin. Leak detection is disabled because this tracing
environment prevents LeakSanitizer from running. Regression properties
use the default checks for __VERIFIER_error, rather than unreach-call,
which specifically checks reach_error.

CTest: 3312 passed, 3 skipped under -L vereda; 111 passed, 28 skipped under
-R kinduction. Both used -j8 with four scheduling slots per test, so at most
two tests ran at once. There were no failures. Logs are under scratch/.

The 12 named SV-COMP tasks were measured on CPUs 65-69, two at a time,
with --property unreach-call --k-induction --max-k-step 3 and a 60 s SIGKILL
limit. Baseline 4471ea5a and this tree both gave 12 UNKNOWN, 0 timeouts and
0 wrong answers. Sum of task wall times: 6.481 s before, 6.580 s after.
The baseline was repeated from its saved binary after the build completed.
Nine tasks still have multiple outer loops; heavy-2 and nested9 exceed the
one-inner-loop shape; pc_sfifo_3 has no constant inner bound.
Per-task times, verdicts and logs are in scratch/{before,after}/.

Follow-up issues: Inner transition abstraction needs checked early outer
iterations. Inner loops longer than k remain inconclusive if cut. Multiple
inner loops, deeper nests and step checkpoint reuse remain unsupported.
