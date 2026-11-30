# Float comparisons under path bounds

Issue #609 asked whether comparisons of a floating-point value against constants could use facts learned from earlier branches. The encoder now keeps floating intervals in its path-local facts and consults them while assuming Boolean conditions. It does not rewrite terms globally, so facts from one path cannot leak to a sibling.

Intervals track open or closed endpoints, whether numeric values remain possible, and whether NaN remains possible. Ordered comparisons exclude NaN only when true; their false branch retains NaN. Equality narrows to a singleton when true and can remove a numeric singleton when false. A single interval cannot represent an interior hole, so that case stays unknown. Facts are keyed by operand and floating-point format, which matters when fp2bv reuses the same bit-vector operand at different formats. Joins form a conservative interval hull and retain NaN if either side permits it.

The `vereda/float_bounds` unit test exercises float and double in native and fp2bv modes, checks each fold with the solver, and checks that sibling paths do not share learned facts. C regressions cover path pruning, retained NaN behavior, and the distinct positive and negative zero bit patterns. The path-bounds regression goes from three checks to one in both native and fp2bv runs.

Validation on LLVM 23.1.6 and camada 0.26:

- `ctest --test-dir build -L vereda -j36 --output-on-failure`: 1,071 tests selected, zero failures, one existing skip.
- `ctest --test-dir build -LE vereda -I 1,8000,7 -j36`: 934 tests selected, zero failures.
- A 100-task hardness diagnostic sweep (1439ead1 versus this change, fixed 60 CPU seconds per task) reduced logged leaf-dead branches from 1,906 to 1,144 (40.0%); `Not(V)` leaves fell from 832 to 99 (88.1%). The sweep logged 99 tasks per side. These are bounded diagnostic counts, not production speedups: different pruning can change the explored bounds.
- Production timing compared current main `0e78d0c2` with the merged branch `627eafab` on 50 tasks, three runs each, 60 CPU seconds and 6 GiB per run, 16 paired workers. Aggregate median CPU was 2,276.07 s versus 2,275.42 s. Two tasks improved by more than 5%: `float-benchs/interpolation.c.p+cfa-reducer` by 19.2% and `float-benchs/interpolation.c.v+nlh-reducer` by 63.7%. Other task medians stayed within 5%. A near-timeout safe neural-network task completed on base in all three runs but timed out once on the head; an isolated three-run comparison then completed successfully on both, with medians 48.64 s and 47.32 s. No completed verdict changed.

The diagnostic and production samples are targeted rather than a full ReachSafety run. This change handles comparisons between one tracked floating value and a constant; it does not propagate intervals through arbitrary floating arithmetic or relationally track two symbolic floating values.
