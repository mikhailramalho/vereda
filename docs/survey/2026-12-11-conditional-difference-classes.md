# Conditional difference classes (#1337)

The constant-step grouping from #1305 now also joins header phis whose
increments agree on every back edge and every matched path through the body.
The original SCEV preservation filter still determines which pairs are eligible;
this change only replaces eligible, unconditionally preserved pairs by a
spanning set of ties. Starts the step cannot evaluate remain excluded.

## Equality and soundness

`BodyTerms` builds hash-consed SCEV expressions for integer adds and subtracts,
without no-wrap flags. Integer constants keep their width. Header phis and all
other body values are opaque SCEVUnknown leaves identified by LLVM value identity.
In particular, a header phi is not replaced by its SCEV add recurrence: doing
that could use a relationship between counters which holds only under other
candidate assumptions. Expressions are memoized per loop. Explicit undef and
poison operands cannot establish term equality; undef/poison select conditions
cannot identify matching paths, since undef is fresh at each use.

For each back edge, compare `term(latch_a) - term(latch_b)` with the expression
`unknown(header_a) - unknown(header_b)`. This is equivalent to comparing the
increments `term(latch_a) - unknown(header_a)` and
`term(latch_b) - unknown(header_b)`. SCEV pointer identity decides equality after
its canonical wrapping sum cancellation. If the latch values are body phis,
compare each incoming value on the same predecessor edge. For selects, require
the identical condition value and compare both corresponding arms. A visited
pair guard rejects cyclic comparisons. Every back edge must pass. The old
constant-step check remains a fast path.

This deliberately conservative comparison does not prove arbitrary identities
between different body values or differently structured control flow. Failure
leaves the original pairwise candidates intact.

For width w, arithmetic is in Z/(2^w). On each path the test establishes
`a' - b' = a - b` for arbitrary header values, even when the shared increment
is conditional, varies each iteration, or wraps. Consequently the difference
candidate preserves itself independently of every other candidate. Entry holds
because each counter equals its own preheader value. Houdini never needs to
remove these candidates. Connecting a class with n-1 ties is equivalent to the
old conjunction of all n(n-1)/2 pair differences: transitivity and subtraction
hold in the same modular ring. The existing union-find only joins pairs already
accepted by the original producer, and ties stay within those components.
Therefore the candidate assumptions have the same meaning in each Houdini round.

## Regressions

`difference_conditional_classes_safe.c` has four unsigned counters with different
starts. Each iteration either adds one shared nondeterministic value to all four
or subtracts two from all four. The property needs both ties to the first counter
and differences between other members. It proves at bound 1 on main and with the
change; the candidate logs contain six pairs before and three ties after.

`difference_conditional_classes_false.c` instead subtracts three from the fourth
counter on one branch. That counter has no proposed difference tie. The other
three counters produce three pairs before and two ties after. Both versions
report FAILED. Both tests run as ILP32 and LP64 regressions under the unreach-call
property. Native clang ASan/UBSan runs use a deterministic bounded nondeterminism
harness over 1,000 executions: the safe case returns zero and the false case
reaches the error handler (exit 86). Leak detection is disabled because the
sandbox's tracing environment prevents LeakSanitizer from running; address and
undefined-behavior instrumentation stay enabled.

## Measurements

Ran all 1,198 tasks in the supplied ReachSafety-Loops list, using each YAML's
unreach-call property and data model. Both the x-1386 main binary (commit
4efb5fc4) and this worktree used their own front end, clang 23.1.6,
`--incremental-bmc --k-induction`, a 30-second wall limit per task, at most
20 concurrent tasks, and CPUs 20–39 throughout.

The first sweep overlapped build/regression work. Head entries collected before
the final build were replaced, and all 30 pairs with differing verdicts or a
transient relink error were rechecked with both binaries, four tasks at a time,
under the same 30-second limit. Every rechecked pair agreed. No incorrect
SUCCESSFUL or FAILED result occurred in any run. The final comparison is:

| Result | Main | Change |
|---|---:|---:|
| SUCCESSFUL | 446 | 446 |
| FAILED | 236 | 236 |
| Timeout | 516 | 516 |
| Candidates proposed | 2,955 | 2,955 |

Every task has the same final verdict and candidate count. For context, main's
initial sweep gave 429 SUCCESSFUL, 230 FAILED and 539 timeouts; the paired
rechecks resolve the cutoff variability. These measurements support no timing
speedup claim. Candidate counts include every `Loop invariant candidate` log
line, including later proposals. The only final ordered-log difference is
`loop-invariants/eq1.yml`: two classes of two counters exchange their pair order,
without a count or verdict change.

There is no measured ReachSafety gain or candidate reduction on this set. The
change is retained for the demonstrated six-to-three reduction on the four
conditional counters, with the same bound-1 proof and no lost answers in the
measured tasks. The unequal-path fixture reduces three pairs to two ties among
the matching counters while retaining the violation.

Both prescribed ctest halves passed: 2,083 and 2,082 tests, zero failures,
five expected skips in total. After the final full Ninja build, the 90 helper
and unit tests passed again. The four new test runs also pass with explicit
candidate-log expectations for the ties and the absence of a tie to the counter
that differs on one path.

Follow-up issues: none. Paths of different shape and updates equal only up to an identity other than addition stay ungrouped.
