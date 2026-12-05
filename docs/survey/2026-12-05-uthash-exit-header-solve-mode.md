# Why uthash SFH test9-2 is slower with evaluated exit headers

The exit-header survey (2026-12-04-incremental-exit-header.md) flags uthash
SFH test9-2 as slower with that change: 91.77 against 106.10 CPU seconds in
its reversed repeat, with equal walk totals and the head exposing 41 checks
at bound 1000 where the base has one. This entry finds where the time goes.
The change makes the walk and the formula no bigger; the same proof is
solved by the other solving path, which is slower here. No fix to the walk
or the encoding removes it, so none is proposed.

## Setup

Base 51ac7722 (the pull request's merge base), head 8abef4e6. Release
builds with LLVM 23.1.6 and Bitwuzla 0.11.1. The configuration is the
survey's task 18: the host data model, every check, `--unlimited-k-steps`
(bound step 1). Local runs are pinned to one core each among CPUs 60-79,
base and head started together.

## Where the time goes

Both builds walk bounds 1 to 1001 with the same checks and symbols at every
bound except 1000 and 1001, and their walk totals match (3.43/3.36 s and
3.08/3.07 s in two pairs). The first loop's header stores its induction
value back to `i`, whose address the second loop takes, so the change
evaluates that header at the cut. At bound 1000 the header exits, and the
walk goes on through the 500 finds and into HASH_ITER, which is cut at its
own 1000th iteration. That bound now holds the 40 memory checks of
HASH_ITER/HASH_DEL plus the HASH_ITER unwinding claim. The base reaches the
same 40 checks one bound later, at 1001, where nothing is cut.

The dumped formulas show the same work: the head's bound-1000 formula and
the base's bound-1001 formula are 1,181,937 and 1,182,892 bytes (the
head's lacks HASH_ITER's last exit; most other changed lines only
renumber definitions); the head's bound-1001 formula
is the base's byte for byte.

What differs is how the proof is solved. At bound 1000 the head's walk
can still resume (HASH_ITER is cut), so `decide` solves on the incremental
solver under assumptions, one query per group of equal checks (11 UNSAT
queries, two of them 14-25 s) and then the unwinding claim (SAT). At bound
1001 the base's walk is complete, so `decideNonIncremental` asserts the
disjunction of the 40 checks and calls check() once. The head's bound 1001
then costs 0.09 s.

| Run (local, solve s) | Base k1000 | Base k1001 | Head k1000 | Head k1001 | Base total | Head total |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| default, pair 1 | 0.04 | 35.07 | 46.96 | 0.09 | 90.9 | 102.3 |
| default, pair 2 | 0.04 | 33.41 | 46.89 | 0.09 | 90.6 | 103.2 |
| default, pair 3 | 0.04 | 34.73 | 49.74 | 0.09 | 95.0 | 110.1 |
| `--multi-property` | 0.04 | 32.73 | 42.44 | 0.09 | 93.6 | 103.0 |
| `--incremental-solver`, 1 | 0.04 | 49.78 | 50.19 | 0.49 | 110.7 | 111.6 |
| `--incremental-solver`, 2 | 0.04 | 47.98 | 50.47 | 0.47 | 108.4 | 112.3 |

With `--multi-property` the head solves one disjunction at bound 1000 under
an assumption and still takes 42.2 s, so splitting into groups is not the
cause. With `--incremental-solver` both builds solve the proof with
`decide`, the base at bound 1001, and the gap closes (110.7/108.4 against
111.6/112.3 s). With `--k-step 999 --fresh-solver`, where both proofs go
through `decideNonIncremental` on a fresh solver, the head's bound 1000
takes 41.2 s and the base's bound 1999 40.3 s.

So the extra 10-15 s is the cost of proving the 40 checks with
assumptions on the incremental solver instead of as an asserted
disjunction. The head does not ask more queries of the walk, keep more
checkpoints or build bigger terms. The checkpoint lead from the review
(a header that retakes and drops a full checkpoint once per outer
iteration) would show as walk time; the walk totals are equal, so it does
not apply to this task.

Removing the difference means changing how `decide` proves assertions on a
resumable bound (an asserted, scoped disjunction instead of assumptions),
which affects every incremental run and needs its own measurements; the
comment in `decide` already records cases where joining checks was slower.

## SV-COMP configurations on the perf machine

`box/perf` (3 runs per side, two pairs at once on performance cores,
`--incremental-bmc`, the task's ILP32 data model, 300 s CPU) shows no
difference in the configurations SV-COMP runs. With unreach-call the base
takes 18.43 s (13.92-18.48) and the head 18.36 s (13.90-18.45), both TRUE:
that property makes none of the 40 memory checks, so no bound has a
proof to move. With valid-memsafety both time out on every
run (300.03 against 300.02 s), so that configuration says nothing either
way. Results: `~/box/perfdata/results/20261204-202756-51ac7722-8abef4e6`
and `20261204-201744-51ac7722-8abef4e6` on the perf machine.

## Tests

`ctest -L vereda` passes on the head build (1,674 tests, one skipped as on
main), and so do the 452 imported tests matching `incremental` or `loop`.
