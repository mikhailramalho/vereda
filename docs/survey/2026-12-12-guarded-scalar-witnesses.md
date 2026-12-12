# Guarded scalar candidates in correctness witnesses

Issue #1278 follows the checked implication representation from #1270.
The driver exports only retained candidates with initiation and preservation
evidence, at base-reachable headers. The witness writer then requires a loop
keyword in an input source file and removes duplicate annotations.
Previously `sourceInvariant()` omitted every guarded candidate.

The exporter now renders the entire claim as `!(left <= right) || (range)`.
Signed source operands widen to `long long`. Unsigned source operands are
interpreted as signed bit patterns with a conditional conversion that avoids
out-of-range unsigned-to-signed casts, including at width 64. Constants use
their signed value. The consequent keeps unsigned-long-long multiplication
and addition, explicit unsigned narrowing to the IR width, optional unsigned
remainder, and the existing wrapping-range membership test. C short-circuit
evaluation skips that consequent when the antecedent is false.

Immutable arguments and strictly dominating instructions can now name source
values when a dominating plain debug assignment identifies them. Every debug
assignment to the selected source variable must identify the same SSA value.
This rejects stale values while allowing an immutable name even when a mutable
variable initially aliases the same value. Existing lexical scope, shadowing,
type, volatility and input-location restrictions still apply. Missing or
foreign operands omit the entire implication. Product and prefix-store
candidates also remain omitted: their separate checked claims cannot be
replaced by scalar range fields.

The compiled predicate test compares C evaluation with APInt semantics at
8, 16, 32 and 64 bits, for signed and unsigned source types, constant and
variable guard operands, negative and boundary values, wrapping sums, and
absent or present moduli. Instrumented range reads verify short-circuiting.
Missing, foreign, transformed and reassigned debug values are omitted.
The native witness test checks every exported invariant at every visited
header of a two-loop decrementing-accumulator program, including initial and
final visits and negative-input zero trips. Both data models are compiled.
The test machine blocks direct 32-bit execution with SIGSYS, so those binaries
run through qemu-i386. The 64-bit runs also pass ASan and UBSan; no 32-bit
sanitizer runtime is installed.

The measurement first runs every expected-TRUE unreach-call task in
`loop-invgen` (28), `loop-lit` (32), `nla-digbench` (26) and `loops` (37).
The comparison cohort consists of every task actually proved by k-induction
by main, independent of witness contents. Each comparison
uses the task's data model, the same frontend and compiler, unreach-call,
k-induction, a 60-second external limit including compilation, two verifier
slots, on ten cores. A second paired run of that complete cohort compares
the main and changed binaries after builds finish; discovery timing is not
used for that comparison.

The ctest halves completed in 245.89 and 233.54 seconds. The first
reported one failure in 2,652 tests: an existing unit test explicitly required
guarded candidates to be omitted. Its expectation now requires the exact
vacuous implication, and its targeted rerun passes. The second reported zero
failures in 2,651 tests. Across both halves and that rerun, all 5,295
non-skipped cases pass, with eight skips.

Discovery produced 51 induction TRUE results, 37 other TRUE results, 30
timeouts and five UNKNOWN results. No task returned FALSE. In the complete
51-task induction cohort, all paired verdicts and proof bounds are unchanged.

| Directory | Induction TRUE tasks | Non-empty witnesses before / after | Invariants before / after | Wall seconds before / after |
| --- | ---: | ---: | ---: | ---: |
| loop-invgen | 24 | 14 / 14 | 35 / 45 | 70.837 / 72.034 |
| loop-lit | 9 | 8 / 8 | 11 / 11 | 2.618 / 2.657 |
| nla-digbench | 0 | 0 / 0 | 0 / 0 | — |
| loops | 18 | 9 / 9 | 18 / 18 | 4.621 / 4.569 |
| Total | 51 | 31 / 31 | 64 / 74 | 78.076 / 79.260 |

`half_2` gains one guarded implication. The other nine new annotations name
immutable values in already checked scalar claims. The median wall time is
0.304 seconds before and 0.270 seconds after; the median paired ratio is
1.013. The aggregate increase is 1.5%, within local timing variation. These
times are guides, not benchmark-box performance claims. No induction TRUE
task was selected from nla-digbench: all 26 expected-TRUE tasks were run, but
24 timed out and two returned UNKNOWN on main.

ESBMC 8.8.0 checked the new regression's witnesses at ILP32 and LP64 and
the new `half_2` witness at ILP32. With correctness-witness validation,
k-induction through bound 10, unreach-call sentinel recognition, standard
checks disabled and all-property checking, all four invariant initiation and
preservation obligations in each run pass, including the conjunction containing
the new guarded implication. No invariant is rejected. All three overall
verdicts remain UNKNOWN: the second loop's exported invariant does not express
the carried relation needed to prove its safety claim. Default first-violation
mode stops at that inconclusive claim before checking the other obligations;
its zero exit status must not be interpreted as successful validation.
This is a limitation of source-expressible witness strength, separate from
the correctness of exporting the checked implication.

Follow-up issues: #1686 (carried relations strong enough for ESBMC to validate the later loop).
