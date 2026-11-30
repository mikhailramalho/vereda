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
