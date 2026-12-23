# Choose the finite table representation by boundary cost

The fallback after compact pattern recognition used at most eight
nondefault runs. A ninth made the verifier build one array store per
nondefault element. Instead, compare the number of those stores with
the cost of one comparison and one choice at each run boundary. Count
a final transition back to the dominant value if necessary. Choose the
balanced tree when it costs at most as many nodes as the store chain.

The runs cover the complete object. Unsigned comparison against the
first index of the upper half selects the correct subtree. The last
leaf extends to the end of the index domain. A concrete read only
visits one path. Symbolic reads can instantiate the whole tree per
distinct index, so the single-read cost comparison does not guarantee a
speedup for every workload. Sparse isolated exceptions still use stores.
The provenance array and the affine and periodic recognizers are unchanged.

## Paired controls

Three alternating pairs on 0481cbdfc, Release with LLVM 23.1.6, two
CPUs and a 15 second external limit. Each LLVM global holds i32 values
with default 22 and repeated runs of smaller positive values. The
assertion checks that a symbolic in-range read is below 32. Times are
median wall seconds. Each timeout exceeded the limit on all three runs.

| Words | Nondefault runs × width | Before | After | Stores in SMT before / after |
|---|---|---:|---:|---:|
| 4096 | 8 × 128 | 0.113 | 0.109 | 0 / 0 |
| 4096 | 9 × 128 | timeout | 0.107 | 1152 / 0 |
| 16384 | 9 × 512 | timeout | 0.106 | 4608 / 0 |
| 4096 | 100 × 4 | 2.109 | 0.107 | 400 / 0 |

Median peak RSS on the nine-run 4096-word control went from 769548
to 41236 KiB. The direct test covers 32- and 64-bit indices, full
pointer and owned tables, a one-byte hole, the out-of-range default
and an overwrite. The focused suite passed 610 tests with two skips.

Follow-up issues: none
