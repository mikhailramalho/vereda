# Memoizing provenance-array candidates

Each load used to revisit the stores and choices below its provenance array. The cache stores the sorted object IDs and the unexplained-read flag for each queried array, independently of the read index. A traversal can reuse a previously queried array anywhere below its root. It follows explained lambdas through to private objects and publishes a summary only after the worklist is empty. A cache hit contributes the same union of IDs and the same logical OR of unexplained reads, including when several paths reach the same array.

The integer-inclusive and integer-excluding queries have separate caches. Recording a new integer-derived object clears the latter. The traversal records every array whose explanation it consulted, including misses. Adding or changing an explanation for one of those arrays clears both caches. Callers expand unexplained reads against the current exposed set after lookup.

Medians of three direct runs per binary and IR file with default flags. Walk time sums all incremental bounds. Peak RSS covers the whole process, including solving.

| Tracker | Walk before (s) | Walk after (s) | Peak RSS before (MiB) | Peak RSS after (MiB) |
|---|---:|---:|---:|---:|
| `27_exStbFb` | 12.465 | 1.223 | 228.8 | 228.8 |
| `32_floppy` | 3.901 | 4.310 | 1278.2 | 1277.1 |

A side-by-side traversal, since removed, compared the sorted IDs and the unexplained-read flag on every candidate query in `27_exStbFb`, the `asm_memory*` and `induction_asm_*` cases, and both memory provenance unit tests. All comparisons matched. Each tracker reproduced its original failing property in all six timed runs.

A second check of 32_floppy, five runs each, gave a median walk of 4.27 s with the change against 5.79 s on main, so its small increase above is noise.

Follow-up issues: none.
