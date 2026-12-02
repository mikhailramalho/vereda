# Connective decisions remaining after the recent folding changes (#653)

Recorded 2026-12-01. Baseline main is 696766e0, including #672, #681,
the floating comparison fixes, selective cache flushing and the word-choice
read fold. The logging branch was merged with that main in a separate
investigation worktree; it is not production code.

## Sample and method

Selected 35 tasks using the previous full sweep's per-task connective counts:
the eight highest-count tasks overall, twelve high-count ECA tasks, twelve
hardness tasks and eight combinations tasks, deduplicated. ECA selection is
capped at two tasks per Problem family, avoiding twelve variants of one
program. Ranking includes conditions containing a negated And or Or;
the totals below count only conditions rooted in those operators.

Fixtures are sv-benchmarks f3feef51. Each task uses its YAML data model,
the unreach-call property and incremental BMC, 60 s CPU and 6 GiB address
space, sixteen jobs pinned to logical CPUs 20–39 and 60–79. All 35 baseline
runs reached the CPU limit. Queries slow the logging build and change walk
progress, so occurrence counts are not counts of distinct source conditions
or performance measurements.

| Rooted connective occurrences | Earlier sweep, same tasks | Current main |
| --- | ---: | ---: |
| branch-side-dead | 2,131 | 2,660 |
| check-safe | 1,382 | 1,807 |
| tasks with these branch decisions | 34 | 34 |
| tasks with these safe checks | 12 | 13 |

Current main's branch counts are 851 hardware-verification-bv, 196
combinations, one sequentialized task occurrence, 482 ECA and 1,130 hardness.
Safe-check counts are 676 hardware, one sequentialized and 1,130 hardness.
The higher counts do not establish a regression: the two builds can reach
different points within the fixed CPU limit.

Large residual groups include negated disjunctions involving arithmetic
and choices in hardware tasks, and negated conjunctions combining joined
Boolean guards with integer equalities. Hardness's general SAT-level
combinations remain solver work. The issue is not already resolved by the
recent merges, but the diagnostic does not establish that any particular
new fold will improve runtime.

## First measured experiment

Test only the inexpensive reverse conjunct-spine lookup when land receives
a Not followed by an And. The opposite order already uses the normal
conjunct lookup. This is separate from the broader inner-conjunction and
negated-conjunction searches rejected in #681, and from #547's rejected
interval-hull analysis. Keep the existing 64-step spine bound and measure
the candidate on the full ECA set before deciding whether to retain it.
The completed comparison rejected the production change; see
[Reverse conjunction-spine lookup](2026-12-02-reverse-conjunction-spine.md).

The residual hardware negated disjunctions involving arithmetic and
choices, joined-guard negated conjunctions with integer equalities, and
hardness SAT-level combinations are deliberately left to the solver.
No further work on these groups is planned under #653.
