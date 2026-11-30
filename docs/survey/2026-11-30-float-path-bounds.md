# Float comparisons under path bounds

Issue #609 asked whether comparisons of a floating-point value against constants could use facts learned from earlier branches. The encoder now keeps floating intervals in its path-local facts and consults them while assuming Boolean conditions. It does not rewrite terms globally, so facts from one path cannot leak to a sibling.

Intervals track open or closed endpoints, whether numeric values remain possible, and whether NaN remains possible. Ordered comparisons exclude NaN only when true; their false branch retains NaN. Equality narrows to a singleton when true and can remove a numeric singleton when false. A single interval cannot represent an interior hole, so that case stays unknown. Facts are keyed by operand and floating-point format, which matters when fp2bv reuses the same bit-vector operand at different formats. Joins form a conservative interval hull and retain NaN if either side permits it.

The `vereda/float_bounds` unit test exercises float and double in native and fp2bv modes, checks each fold with the solver, and checks that sibling paths do not share learned facts. C regressions cover path pruning, retained NaN behavior, and the distinct positive and negative zero bit patterns. The path-bounds regression goes from three checks to one in both native and fp2bv runs.

Validation on LLVM 23.1.6 and camada 0.26:

- `ctest --test-dir build -L vereda -j36 --output-on-failure`: 1,112 tests selected after merging current main, zero failures, one existing skip.
- `ctest --test-dir build -LE vereda -I 1,8000,7 -j36`: 934 tests selected, zero failures.
- A 100-task hardness diagnostic sweep (1439ead1 versus this change, fixed 60 CPU seconds per task) reduced logged leaf-dead branches from 1,906 to 1,144 (40.0%); `Not(V)` leaves fell from 832 to 99 (88.1%). The sweep logged 99 tasks per side. These are bounded diagnostic counts, not production speedups: different pruning can change the explored bounds.
- Production timing compared current main `a34f4ba3` with the merged branch `da481e76` on 50 tasks, three runs each, 60 CPU seconds and 6 GiB per run, 16 paired workers. Aggregate median CPU was 2,286.15 s versus 2,283.71 s. Two tasks improved by more than 5%: `float-benchs/interpolation.c.p+cfa-reducer` by 19.3% and `float-benchs/interpolation.c.v+nlh-reducer` by 60.6%. `neural-networks/softsign_w16_r1_case_1_safe` was 5.0% slower (3.40 s to 3.57 s); other task medians stayed within 5%. A near-timeout ECA task completed on base in all three paired runs but timed out once on the head; an isolated three-run comparison then completed successfully on both, with medians 49.04 s and 46.94 s. No completed verdict changed.

The diagnostic and production samples are targeted rather than a full ReachSafety run. This change handles comparisons between one tracked floating value and a constant; it does not propagate intervals through arbitrary floating arithmetic or relationally track two symbolic floating values. Since folding can remove earlier properties and shift later property IDs, the float-cast regression checks the diagnostic message rather than a fixed assertion ordinal.
