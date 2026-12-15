# Reachable base execution between inner-transition retries

Issues #1820 and #1821 concerned false TRUE answers on recurrent softsign and
tanh networks, followed by expensive induction retries after the soundness fix.
The starting revision for this investigation is fffc0a1bf. The benchmark checkout
is eb5dbd4c217. Runs use the BenchExec configuration's incremental BMC,
k-induction, ILP32, and unreach-call property.

## Soundness on current main

The cut-retention fix described in the 2026-12-14 callee-loop-cuts survey is
already present. Each active loop's frame retains its entry cut count across
callee suspension; checkpoint rollback also restores the cut counter. There is
no new walker soundness change here. A timeout is not a correct answer or a
proof that the program is safe.

The replay sample has eleven softsign networks (width 16, rounds 2 through 4;
widths 32 and 64, rounds 1 through 4) and four tanh networks (widths 32 and 64,
rounds 1 and 2). Round 1 uses unsafe case 0; later rounds use unsafe case 1.
All fifteen sequential main runs reached the 60-second run limit without a TRUE.
Parallel main found the named softsign counterexample in 43.50 seconds; the
named tanh run reached the same limit without a verdict.
Every one of these inputs reaches reach_error natively when each nondeterministic
float returns -1.0f. Native builds use Clang 23, optimization level 1, floating
point contraction disabled, and address and undefined-behavior sanitizers.
The 32-bit sanitizer runtime is unavailable; the 64-bit sanitizer runs have no
address or undefined-behavior diagnostic. Leak detection is disabled because
LeakSanitizer cannot inspect processes in this execution environment.

## Scheduling without a weaker proof

An inductive step starts at an arbitrary state. Its inner-loop transitions may
need several rounds of replacement, candidate checking, comparison and relation
refinement, and back-edge hypotheses, all at the same induction depth. Previously
sequential execution completed this entire sequence before extending the exact
base prefix. A satisfiable arbitrary-state obligation is not a program execution.

Before retrying an inner transition, the sequential driver now advances the base
by its existing next-bound progression. The separate step solver and all of its
remaining obligations survive. A terminal base verdict can end verification;
a truncated base cannot discharge the step. The parallel step worker already
has an independent base worker and does not perform this cooperative advance.
No solver deadline, new bound, numeric allowance, function-name test, file-name
test, or property-file test selects the work.

The base and induction depths are tracked separately. A base prefix deeper than
the induction depth covers all of its required initial executions. The driver
reuses that prefix's completion and candidate-initiation evidence while still
trying intervening induction depths. This matters for the existing inner
back-edge hypothesis regression: its proof at depth three must remain available
even when a retry has already extended the base to depth five. The IR also stays
alive while the suspended step refers to it.

Scalar candidate rejection alone does not request another base bound. Existing
query scheduling and all candidate initiation, preservation, ordinary property,
and unwinding obligations are retained. Five false regressions permit an earlier
base counterexample before the diagnostic message for their original refinement.
Their expected failing verdicts remain mandatory.

## Experiments and remaining cost

On the starting binary, sequential induction on each named issue program stays
inside depth-one refinement through a 60-second run. The separate softsign base
finds the counterexample in 37.53 seconds, with 0.336 seconds walking and 36.919
seconds solving. The separate tanh base exhausts its 8 GiB address-space budget:
its last exact query dominates the run. Timings are local guides, not benchmark
performance claims.

The final sequential softsign run finds the counterexample in 33.46 seconds.
Its completed base walking and solving phases total 30.420 seconds, and its
completed step walking and solving phases total 2.257 seconds. The final
parallel run finds it in 42.56 seconds: base phases total 34.860 seconds and
completed step phases total 16.950 seconds. Parallel phase times overlap and
the winning base interrupts an unfinished step query.

For tanh, the final sequential run reaches the assertion query at base bound
127 while the step is still at depth one, but reaches the 90-second run limit.
Completed base phases total 27.223 seconds and completed step phases total
18.258 seconds; the interrupted exact base query is additional work. In the
parallel run the base reports memory exhaustion under its half of the 8 GiB
combined address-space budget, while the step continues refining. The run
reaches 90 seconds without a verdict. These are failures to finish, never FALSE
or TRUE answers.

A broader experiment deferred queries containing only unwinding obligations.
It reduced the local softsign run to about 16 seconds, but delayed the existing
proof with an infeasible, distant loop under unlimited BMC. That experiment was
removed. The delivered change preserves the original unwinding-query policy.

The unrestricted tanh query still requires too much exact floating-point solving.
It is not a lost cut, a retired enclosing loop, or a successful proof. Improving
that arithmetic query is a separate PR-sized piece of #1821; this change does
not claim to solve it. Its full false and safe range regressions are KNOWNBUG
with a recorded non-verdict, so ordinary completions that change that verdict
are reported for review. Concrete -1.0f false twins and safe output-range twins exercise the
same networks without that unresolved symbolic query.

The extracted issue regressions retain the original coefficients, tensors,
network calls, and nondeterministic input domains. Shared headers remove only
unreachable amalgamation declarations and unrelated networks, use the platform's
size_t, and translate abort-based input restrictions to __VERIFIER_assume.
Every new C program is compiled and executed natively with both sanitizers.
False cases reach the error stub; safe twins return normally.

The main comparison covers 6,781 regression executions: 6,520 pass and 261
skip after environment-specific reruns. The changed binary retains every one
of those passes and adds 18 passing executions. The four unrestricted tanh
executions exceed the requested full-slice outer limit; an isolated rerun
classifies all four as known memory failures. Aggregating the frozen slices
and that rerun gives 6,538 passed, 265 skipped, and zero failed out of 6,803.
The focused regression check also reports zero failures across 40 executions,
including the unchanged depth-three proof.

Follow-up issues: #1821.
