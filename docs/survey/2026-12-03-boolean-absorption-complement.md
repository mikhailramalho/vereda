# Absorption by either conjunct and complement reduction (#780)

Recorded 2026-12-03. Adopted, both rules.

## Rules

Rule 1 widens the absorption in `Terms::lor`: `a || (b && a)` and
`(b && a) || a` now fold to `a`, as `a || (a && b)` already did. Rule 2 is
complement reduction: `a && (!a || b)` becomes `a && b` in `Terms::land` and
`a || (!a && b)` becomes `a || b` in `Terms::lor`, in every operand order,
with `a` keeping its side. Both compare only the direct children of the
other operand; neither scans a spine or distributes. Rule 2 loops on the
remaining operand instead of recursing, so a chain of such operands costs
no stack.

Unit tests in `tests/boolean_facts.cpp` cover every operand order with
plain and negated operands, prove each result equal to the original with
raw solver connectives, and check that deeper or unrelated patterns keep
their operand. `vereda/float_bounds` built a 40-arm disjunction on
`positive` itself, which rule 1 now collapses back to `positive`; the chain
now starts from a guarded arm so that it still reaches the bounded fallback.

## How often they fire

Counted with an instrumented build of both rules on the box (efficiency
cores), main `e50abef4`. In the whole regression suite (7,997 tests, 120 s
timeout), rule 1 fired 789 times in 10 runs, 383 times each in
`esbmc/github_2377` and `github_2377_2` (once per incremental bound). Rule 2
fired 345 times in `land` over 55 runs (254 in `overflow_22_wordplay`) and
4,627 times in `lor` over 470 runs, 371 of them only once. Of the watchlist,
only rule 2 in `lor` fires: 12 times in `32_floppy` and `11_cars`, 55 in
`27_exStbFb`, 305 in `33_s3_srvr_blast_04`, once in `lib_logf_false`.

On all 1,263 ECA tasks (unreach-call, incremental BMC, 30 s CPU), rule 1
never fired. Rule 2 fired in every task, at least 4,096 times in `lor` in
816 of them and up to about 270,000 times in Problem08; the guards of the
long if/else-if chains are where it applies.

## Performance

`box/perf` on the performance cores against main `e50abef4`, uninstrumented
builds: rule 1 alone (47bd7d45), rule 2 alone (e92924b7) and both (a711b885).

Watchlist and the tests where the rules fire most, `box/perf --tests`. No
side reports a regression; verdicts agree. Wall seconds, base to head:

| Test | Rule 1 | Rule 2 | Both |
| --- | ---: | ---: | ---: |
| `esbmc/32_floppy` | 27.66 → 27.40 | 27.42 → 27.75 | 27.45 → 27.72 |
| `esbmc-nonz3/33_s3_srvr_blast_04` | 66.85 → 66.00 | 66.72 → 66.14 | 66.06 → 66.78 |
| `esbmc-unix2/27_exStbFb` | 106.77 → 107.06 | 106.49 → 106.75 | 105.33 → 107.18 |
| `esbmc/github_10063_heap` | 4.22 → 4.16 | 4.18 → 4.23 | 4.23 → 4.24 |
| `esbmc/11_cars` | 7.83 → 7.79 | 7.79 → 7.85 | 7.90 → 7.80 |
| `vereda/lib_expf_false` | 1.84 → 1.85 | 1.86 → 1.86 | 1.86 → 1.84 |
| `vereda/lib_sinf_false` | 1.83 → 1.82 | 1.83 → 1.83 | 1.84 → 1.83 |
| `vereda/lib_erff_false` | 1.53 → 1.52 | 1.53 → 1.53 | 1.51 → 1.53 |
| `vereda/lib_sin_false` | 1.49 → 1.51 | 1.51 → 1.48 | 1.49 → 1.51 |
| `vereda/lib_logf_false` | 0.74 → 0.73 | 0.74 → 0.73 | 0.74 → 0.74 |
| `vereda/mem_store_chain_reads` | 3.47 → 3.45 | 3.45 → 3.46 | 3.44 → 3.48 |
| `esbmc/github_302` | 2.34 → 2.33 | 2.36 → 2.35 | 2.31 → 2.35 |
| `esbmc/github_2377` | 0.32 → 0.28 | 0.32 → 0.32 | 0.32 → 0.28 |
| `esbmc/github_1068` | 2.96 → 2.99 | 2.80 → 2.09 | 2.79 → 2.11 |
| `esbmc/overflow_22_wordplay` | 0.24 → 0.23 | 0.23 → 0.20 | 0.23 → 0.20 |

ECA: the 175 tasks that main or the instrumented head solved within 30 s
in the count run, 3 runs a side, 60 s CPU, 6 GB. All 175 are correct on
every run on both sides with either rule set. Rule 1 does not fire on ECA,
so it was not timed there.

| Head | Base CPU s | Head CPU s | Change | Faster | Slower |
| --- | ---: | ---: | ---: | ---: | ---: |
| Rule 2 | 1,218.8 | 1,201.7 | -1.40% | 14 | 19 |
| Both | 1,217.1 | 1,201.4 | -1.29% | 15 | 23 |

Faster and slower count tasks whose median moved by more than 5% with the
two sides' ranges apart. The moves are solver sensitivity, in both
directions, in the same tasks under either head: Problem06_label47 31.2 s
to 18.5 s and Problem06_label58 32.1 s to 20.0 s, against Problem06_label27
16.7 s to 21.9 s and Problem18_label10 18.0 s to 23.2 s. The smallest
tasks (Problem01 to 03, under 1.5 s) are 0.02 to 0.08 s slower. In the 30 s
count run (efficiency cores, instrumented head) each side solved 168 tasks,
seven gained and seven lost, all within 4 s of the limit.

## Validation

On main `a4422b78`, `ctest -L vereda` passes (1,460 of 1,461 tests, the
existing `path_facts_late_branch` skip); on `e50abef4` so does the imported
sample `ctest -LE vereda -I 1,8000,7` (443 pass, 491 skip), both on CPUs
20-39 and 60-79. The
instrumented build ran the whole suite on the box with a 120 s timeout;
only `esbmc/deep_binary_chain_pass`, which needs longer, failed.

## Walk cost of the complement test

Rule 2 is tried on every `land` with an Or operand and every `lor` with an
And operand, far more often than it fires. The first version tested each
child with a helper that looked up both terms' nodes, up to eight hash
lookups per call; on Problem18_label10 (`--unwind 9 --dump-smt-only`, one
core, 4 runs a side, main `9b830d2c`) the walk went from 5.00-5.14 s to
5.91-5.99 s. `negates` now reuses the node `land` and `lor` already have for
the other operand, so a negated operand costs a pointer comparison and a
plain one a single lookup per child: 5.60-5.70 s. The rest is the lookup of
each child's node; a `Ref` does not carry its operator.

## Decision

Both rules are adopted. Rule 1 is rare and costs nothing measurable. Rule 2
fires on nearly every program with branches; it moves single ECA tasks by
up to 40% either way, but the total falls slightly, no task changes
verdict and the watchlist stays within noise.
