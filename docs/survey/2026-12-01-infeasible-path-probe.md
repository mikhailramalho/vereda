# Asking the solver whether a path is still feasible during the walk (#598)

Recorded 2026-12-01. Not adopted; #598 is closed as not planned.

## The idea

The decided-guards sweep (main 737a44ff) found 582 K branches, in 4,860
ReachSafety tasks, reached on a path whose guard was already infeasible.
Under `--incremental-bmc` the walk asks the solver nothing about branches,
so only folding prunes such paths. The proposal was a cheap periodic
probe: ask the solver about the path guard once it has grown by some
number of conditions since the last check, cache the answer by guard, and
cut the path when it is unsatisfiable.

## Measurements

On main 6050a9b8, after the path facts of #595 and #672 and the bounds
checks of #677.

Infeasible blocks at `--unwind 3 --no-unwinding-assertions
--dump-smt-only`, over 96 sampled ReachSafety tasks in 8 suites, are still
common: 28.3% of blocks in Sequentialized (`systemc/bist_cell` 60.3%,
`systemc/transmitter.03` 51.1%), 43.1% in Loops (`loop-invgen/heapsort`
56.8%, `nla-digbench-scaling/knuth_valuebound10` 52.8%), and 67.8% in
`hardness_floats_has_floats_file-125`.

A prototype probe in `Walk::block` (every 16 conditions, a 2 ms solver
timeout, adaptive backoff), on 60 ReachSafety tasks under
`--incremental-bmc` with 15 s each, solved 28 tasks against base's 28, in
443.6 s against 438.4 s. No task was faster by 0.3 s or more; four were
slower, by 0.56 to 1.56 s.

The reason is the solver, not the walk. A `checkSatAssuming` during the
walk switches Bitwuzla into incremental mode, which turns off its
non-incremental preprocessing, and that roughly doubles the solve on the
same formula (`pals_lcr.7.1` at bound 12: 0.376 s to 0.764 s). Renewing
the solver (`terms.renew(/*force=*/true)`) before the final, non-incremental
solve does not recover it:

| task | base | probe every 8, renewed | probe every 16, renewed |
| --- | ---: | ---: | ---: |
| `bist_cell` (k = 8) | 0.15 s | 0.13 s | 0.15 s |
| `heapsort` (k = 7) | 3.46 s | 3.41 s | 3.45 s |
| `transmitter.03` (k = 5) | 0.53 s | 0.58 s | 0.56 s |
| `knuth_valuebound10` (incremental) | 1.27 s | 1.33 s | 1.29 s |
| `hard-u_valuebound20` (incremental) | 1.83 s | 1.79 s | 1.87 s |
| `pals_lcr.7.1` (incremental) | 1.29 s | 1.81 s | 1.82 s |
| `Problem01_label37` (incremental) | 1.35 s | 1.68 s | 1.66 s |

## Conclusion

On these tasks the walk already takes 2 to 50 ms, and Bitwuzla's
preprocessing removes the infeasible guards cheaply once it has the whole
formula, so a query during the walk costs more than the terms it saves.
Any later idea that asks the solver while walking should account for the
switch to incremental mode, which costs more than the query itself.
