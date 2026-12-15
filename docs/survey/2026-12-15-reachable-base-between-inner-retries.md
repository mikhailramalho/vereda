# Reachable base execution between inner-transition retries

Issues #1820 and #1821 concerned false TRUE answers on recurrent softsign and
tanh networks, followed by expensive induction retries after the soundness fix.
The replay uses incremental BMC, k-induction, ILP32, and unreach-call property.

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
and unwinding obligations are retained. Five false regressions cap the base at
one bound so that each must exercise its original refinement diagnostic.
Separate retry-base regressions require cooperative base growth.

## Experiments and remaining cost

The softsign replay finds its reachable counterexample with cooperative base
growth. The tanh replay reaches the assertion query at base bound 127 while
the step is still at depth one, but does not finish within the run limit.

A broader experiment deferred queries containing only unwinding obligations.
It reduced the local softsign run to about 16 seconds, but delayed the existing
proof with an infeasible, distant loop under unlimited BMC. That experiment was
removed. The delivered change preserves the original unwinding-query policy.

The unrestricted tanh query still requires too much exact floating-point solving.
It is not a lost cut, a retired enclosing loop, or a successful proof. Improving
that arithmetic query is a separate PR-sized piece of #1821; this change does
not claim to solve it. The four tanh network tests and their unused header
have been removed. The softsign tests remain.

The extracted issue regressions retain the original coefficients, tensors,
network calls, and nondeterministic input domains. Shared headers remove only
unreachable amalgamation declarations and unrelated networks, use the platform's
size_t, and translate abort-based input restrictions to __VERIFIER_assume.
Every new C program is compiled and executed natively with both sanitizers.
False cases reach the error stub; safe twins return normally.
The focused regression check also reports zero failures across 40 executions,
including the unchanged depth-three proof.

Follow-up issues: #1821.
