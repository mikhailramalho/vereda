# Bounds shared by disjunctive alternatives

Recorded 2026-11-30. Issue #547, based on current main at 76644853 merged
with the #596 branch at f5aeb62b. The merge baseline is built separately
and kept as an immutable binary for comparisons.

## Design

The finite-constant alternative rule from #596 remains the fast path.
For other disjunctions, Terms::narrow now analyzes each alternative using
an overlay of local numeric facts. A term gets the hull of bounds from
both alternatives; a fact missing on one alternative can use an existing
outer bound, otherwise it is dropped. Only exclusions valid on both sides
survive. The resulting hull intersects the outer facts.

Or holding and And failing have two alternatives. A Boolean ITE uses its
guard true with the yes arm, or false with the no arm. The overlays are
private to each alternative and never enter global term caches. Unknown
or truncated analysis only weakens the inferred facts. It does not make
solver queries or change which execution paths are valid.

For direct comparisons in both arms of a Boolean ITE, the corresponding
data choice also gets the hull of its arm bounds. Its raw node is built
without contextual ITE folding, which would reenter narrow and reset the
budget. At most two such choices are considered per split.

A narrowing call shares four general splits across recursive calls, with
maximum depth four. General analysis requires at most 32 distinct nodes
in its input connective and records at most 16 terms per alternative.
The finite-constant fast path retains its separate shared 64-node budget.
These limits intentionally leave large joined guards to the solver.

## Tests

The new disjunction_bounds unit test checks every inferred numeric bound
and excluded value with Bitwuzla against the original condition. It covers
shared bounds, a term missing on a sibling, signed and unsigned comparisons,
common versus one-sided exclusions, false conditions, Boolean ITEs and the
corresponding data phi, outer fact restoration, and deep-budget fallback.
The source regression uses (x < 5 && y < 3) || (x < 8 && y > 9): the
contradictory x >= 8 check drops from one check on base to zero on head.
Its feasible x == 7 && y == 10 counterpart still reports FAILED.

## Limits selected by measurement

The initial version allowed 16 splits, depth eight and 32 terms per
alternative, without the 32-node connective cutoff. It passed all 1,180
Vereda tests but increased formula construction for ECA Problem12_label51
at unwind 3 from 1.08 to 1.67 s, with a slightly larger formula (429,439 to
432,551 bytes). That version is not retained.

With the tighter limits, a six-task dump sample uses ECA, hardness and
hardware-verification-bv fixtures from sv-benchmarks f3feef51. On the ECA
Problem12 case, construction is 1.057 to 1.072 s and the formula is
429,439 to 431,141 bytes (23,878 to 23,898 parenthesized nodes). Problem18
and the completed hardness/hardware dumps are unchanged. The ridecore task
hits the 30 s CPU cap on both binaries without producing a formula. These are formula
measurements at unwind 3, not final-solving speedups. The sample does not
demonstrate a general solver speedup.

The bounded implementation completes the general disjunction propagation
requested by #547. Relational facts between values remain tracked in #368.

Follow-up issues: #368.

## Validation

The final implementation passed the 1,180-test Vereda suite with zero
failures and one expected skip (lib_sprintf_overflow), in 75.10 s with eight
jobs. Cores 40–79 were used for builds, tests and measurements.

The exact-baseline tests/bench.py comparison reports no regressions:

| task | base wall s | head wall s | base/head peak MB |
| --- | ---: | ---: | ---: |
| mem_store_chain_reads | 8.32 | 8.32 | 1186 / 1186 |
| github_302 | 7.98 | 7.96 | 298 / 298 |
| 32_floppy | 72.39 | 71.87 | 1447 / 1434 |
| summary_matrix_product | 0.13 | 0.12 | 38 / 37 |

These are local samples and show no material overall speed change. The
concrete improvement is folding the demonstrated disjunctive bounds during
the walk, with solver-equivalence coverage and bounded extra work.

The imported sample (`-LE vereda -I 1,6500,61`, eight jobs, a five-minute
cap) completed all 107 registered tests with 52 passes, 55 skips and
zero failures in 67.14 s.
