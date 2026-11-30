# Comparisons the path decides

Recorded 2026-11-30. Issue #596 asks why comparisons that a solver decides
remain open in the term builder, and whether path facts or the exclusion cap
are responsible.

## Investigation

Merged current `origin/main` at `cf4f4ab1` into an investigation-only build
of `contrib/decided-guards`. Sampled two ECA tasks, two hardness tasks and two
hardware-verification-bv tasks at a 60 s CPU limit. The logging build makes
solver queries at each branch and therefore changes how far a task gets; all
six reached the limit. Its occurrence counts are useful for pattern
classification, not performance comparisons.

The sample logged 8,250 `branch-side-dead` cases across five tasks. Plain
`eq(V,C)` accounted for 185 occurrences in two tasks. The largest grouped
patterns were `eq(and(_,C),C)` (4,817 occurrences in two tasks) and
`eq(zext(_),C)` (443 in one). These counts include repeated loop visits and
are not distinct static branches.

Detailed rows did not point to the `MaxExcluded` cap as the main cause. In
the inspected ECA rows, the compared memory-loaded values had no individual
fact; in the hardware rows, their available ranges were broad (for example,
0..255) and `excluded` was empty. Several hardness rows instead compared
arithmetic or ITE expressions under accumulated unsigned bounds. The
remaining decisions depend on relationships between expressions and the
whole path guard, beyond the independent intervals and equalities kept by
`Encoder::Facts`.

The ECA examples are joins of several state and input conditions. At a join,
`Walk::common` correctly keeps only facts shared by every incoming path, but
the merged guard still contains a disjunction of those paths. The solver can
use correlations in that guard that the local fact map does not represent.
The hardware example similarly combines bit-vector predicates across
variables; a single-term range cannot establish the result.

## Late branch conditions

A broader sample selected 32 tasks with the most direct constant comparisons
in the original logs, including combinations and OpenSSL. It exposed a
separate gap: a comparison may be built before an assumption that settles
it, then used by a later branch. `Encoder::value` follows equality roots,
but does not apply newly learned ranges to that already-built Boolean term.
For example, compute `p = x == 8`, assume `x < 5`, then branch on `p`.
The old walk creates one contradictory check; applying `Encoder::assuming`
to the condition at the branch creates zero. A companion with `x < 10`
retains the failing branch. This uses the existing bounded simplifier and
its cache per fact map.

The branch condition is simplified only under facts true at that block,
so its result is equivalent there. The original term and memory remain
unchanged. Both the guards and edge facts use the simplified condition.

The short diagnostic runs suggest a modest reduction, but their cutoff
counts must not be read as a speedup or a complete classification. The
remaining comparisons still require investigation.

## Decision

Beyond reapplying facts at late branches, no change to `MaxExcluded` or the current fact join is justified by this
sample. Increasing the exclusion cap would not address the common bit-vector
and joined-guard patterns. A general solver query at every branch would
recover more decisions, but the diagnostic build already shows that these
queries are expensive and perturb walk progress. A future optimization needs
to target relations that can be derived cheaply from the path guard (or a
bounded relational domain), and should be evaluated separately from solver
query overhead.

This is a classification, not a complete census: the sample is small,
instrumented, and stopped at 60 s per task. No performance or total-reach
claim is made.

## Validation

The existing Vereda suite passed all 1,113 registered tests with one expected
skip (`lib_sprintf_overflow`), in 81.51 s on cores 40–79 with eight jobs.
The two new delayed-branch regression tests passed separately after
reconfiguration. No runtime speedup is claimed from the instrumented sweep.

## Long assumptions

Exact query dumps exposed a second cause: the 64-node literal budget stops
inside long state-machine assumptions. In the combinations sample, an
assumption requires a signed byte to be nonnegative and another byte to
equal it. Some of the later equalities are outside the budget; a subsequent
comparison of the equal byte with -1 stays open. Doubling the shared budget
to 128 retains these facts. The walk still visits each (term, sign) once,
and all branches of a condition share the limit. Unit coverage includes a
40-conjunction chain and a large shared DAG to check the bound.

An eight-task, 10-second diagnostic probe reduced direct equality hits from
313 to 288 and total side-dead hits from 1,131 to 956. These are progress-
dependent counts, not timings; the direct byte/-1 shape largely disappears.
No exclusion-cap change was needed.

The 128-node change passed the full Vereda suite with zero failures and
one expected skip, plus the new bounded literal tests. An exact-base
benchmark of the delayed-branch change was flat on mem_store_chain_reads
(8.10 to 8.04 s) and github_302 (7.07 to 7.28 s); 32_floppy moved from
110.26 to 96.52 s, with peak memory 1,332 to 1,454 MB. These are individual
benchmark measurements, not stable aggregate speedup claims.

## Choice guards implied by bounds

The OpenSSL query dump was only two input symbols: a signed comparison on
`ite(g, ite(h, 8640, 8466), 8640)` required the result to be below 8513.
The outer 8640 arm cannot satisfy the bound, so g must hold. The old facts
kept a bound on the choice but never learned g. When narrowing a choice now
excludes exactly one constant arm, the encoder records the required guard
and its Boolean literals. This compares the constant's signed and unsigned
values with the existing bounds and exclusions; it adds no solver query or
new data expression. It intentionally leaves symbolic arms alone.

Solver-equivalence unit cases cover both arm orders, signed and unsigned
comparisons, negative constants, a symbolic surviving arm, cases where
both guards remain possible, and fact restoration. The C reproducer goes
from one check to zero; its feasible counterpart still fails. The full
1,116-test Vereda suite has zero failures and the expected sprintf skip
(77.50 s). The diagnostic probe's plain equality count went from 288 to 90;
counts remain dependent on progress under the 10 s limit.

## Exclusions across equalities

The finite-set probe exposed an independent fact-loss bug. Both the
encoder's equality-root merge and the term builder's equality narrowing
intersected only interval endpoints, discarding previously learned
exclusions. Learning `x != 5`, `y != 6`, then `x == y` therefore forgot both
holes, even without a CFG join. Bounds intersection now unions the two
exclusion sets, retaining the existing cap of eight. Both callers use the
same intersection helper.

A new unit test failed before this change and passes after it. It covers
exclusions on both equality roots, a three-term equality chain, and two
non-leaf sums (the narrowing-only route). The C reproducer changes from
one check to zero, and its feasible counterpart still reports FAILED.
The focused unit and source tests pass.

## Finite input alternatives

The remaining input validation in the combinations sample rejects inputs
unless they equal 1, 2, 3, 4, 5 or 6. The fact map did not retain the
interval implied by this disjunction. A bounded alternative walk now
recognises equalities of one bit-vector term to constants and intersects
its facts with their signed and unsigned enclosing intervals. It handles
Or, negated And and the Boolean ITE forms of those connectives, with one
64-node budget shared by all literals in a narrowing call. It abandons an
alternative set if any leaf is unsupported, refers to another term or
exceeds the budget; it never keeps partial alternatives as a bound.

The interval is an over-approximation and does not represent holes. Unit
solver checks cover exclusions leaving a singleton, negated validation,
negative constants, 64-bit values, sparse sets, mixed-variable alternatives,
and budget exhaustion. The C regression drops its contradictory check,
while the feasible counterpart remains a failure. In the diagnostic probe
this improves available intervals but does not eliminate the residual
input==2 example: it also depends on correlations with the state-machine
variables at joins.

Cumulative validation after finite-set inference: all 1,120 registered
Vereda tests complete with zero failures and one expected skip, in 75.56 s.
The source test for finite membership changes from one contradictory check
to zero, with the feasible member still reachable.

## Boolean exclusions beside coarse joined intervals

The remaining repeated `input == 2` example had interval [2,4], no numeric
exclusions, but Boolean facts `input == 3` and `input == 4` both false.
Relearning the whole guard recovers the singleton, but would repeat earlier
work. A comparison against a constant now consults those Boolean facts
when the other operand is a leaf whose interval contains at most eight
values. If every other value is false, the equality is true. It does not
expand data DAGs, query the solver, or reset the Boolean/ITE budgets for
subdecisions. Tests cover a genuine singleton, an unknown alternative,
the eight/nine-value boundary and a 64-bit interval ending at UINT64_MAX;
the singleton's implication is also checked with the solver.

## Limiting inferred guards and runtime

Learning large compound phi guards changed 32_floppy's solver formula
unhelpfully. On identical precompiled IR, base used 86.33 s CPU / 1,327 MB;
the broader choice inference used 97.47 s / 1,729 MB. The finite-alternative
rule was neutral in that comparison (the variant without it used 97.68 s /
1,732 MB). Restricting inferred guards to four DAG nodes retains simple
predicates and their negations and avoids these large guard rewrites.

The restricted rules used 68.98 s CPU / 1,456 MB in a first run. A repeated
pair on the same IR gave base 80.32 s CPU / 1,332 MB and head 67.21 s /
1,456 MB (wall 80.54 to 67.36 s). Memory remains about nine percent higher,
even though runtime improves; these are local measurements of one task.
The bounded-guard unit case uses a symbolic arm so earlier global constant
folding cannot bypass the guard-size limit.

## Clean diagnostic comparison

Used immutable base and head binaries on 32 tasks selected for frequent
direct constant comparisons in the original sweep, with 15 s CPU per task.
An earlier exploratory run overlapped binary rebuilds and is not used for
this comparison. Base is cf4f4ab1, head contains all changes described here.

| side-dead pattern | base | head |
| --- | ---: | ---: |
| eq(V,C) | 1,527 | 132 |
| Not(eq(V,C)) | 956 | 30 |
| all side-dead patterns | 5,477 | 1,598 |

Counts depend on how far the instrumented walk gets and are not a speedup
measurement. No sampled direct case had eight excluded values: increasing
MaxExcluded is not supported by the evidence. The residual direct cases
have broad intervals such as [1,6] and no Boolean exclusions for alternative
values; the solver uses correlations in joined guards. General disjunction
propagation remains #547; relational facts used by overflow checks remain
#368. This completes #596's classification and fixes the demonstrated local
fact losses, while retaining those broader tasks separately.

Follow-up issues: #547, #368.

## Final validation

The final 1,120-test Vereda suite passed with zero failures and the one
expected sprintf skip in 72.16 s. The corrected guard-size test and the
UINT64_MAX boundary unit test also pass directly. A 107-test imported
sample (`-LE vereda -I 1,6500,61`, eight jobs, capped at five minutes)
completed with 52 passes, 55 skips and zero failures in 71.33 s.

A short exact-base benchmark after all restrictions is flat:
mem_store_chain_reads wall 8.19 to 8.15 s (1,186 MB both), github_302 wall
7.25 to 7.24 s (294 MB both), and summary_matrix_product 0.13 to 0.12 s.
The separate repeated 32_floppy pair is recorded above, including its
remaining memory increase.

A final six-task diagnostic probe (two ECA, two hardness and two hardware
verification tasks, 30 s CPU each) leaves 25 plain equality hits and one
negated plain equality hit. Most side-dead cases there are instead
comparisons of bitwise or arithmetic expressions (3,201 bit-mask equality
hits and 1,391 multiply/choice equality hits). These are not evidence for
raising the per-term exclusion cap or retaining invalid facts at joins.
