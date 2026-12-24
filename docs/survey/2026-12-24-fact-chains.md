# Sharing equality walks on one path

On d403524df, the encoder walks an equality chain both to replace an SSA
value by its representative and to find its bounds. When the last link
points to a constant without a fact of its own, the representative is the
constant and the bounds live on the preceding link. The cache stores both
answers for each traversed prefix. A direct binding stays on the original
lookup path. Holding the persistent trie root keeps the cached fact
addresses alive. A different root invalidates the cache before its next
use. Joins still see the original equalities.

## Measurements

The paired builds used GCC 15 Release, LLVM 23 and Bitwuzla. Generate N
unsigned nondeterministic inputs, assume x[i-1] == x[i] in ascending order,
then assert x[0] == x[i] for i = 2 through N-1. Emit straight-line C and
use --unwind N+2. Each run finished SUCCESSFUL without solver checks.
Median walk seconds over three pairs with alternating order on a shared
host were as follows.

| Inputs | Base | Change | Peak MB, base / change |
|---:|---:|---:|---:|
| 1,000 | 0.435 | 0.201 | 54 / 54 |
| 2,000 | 1.629 | 0.730 | 80 / 81 |
| 4,000 | 5.393 | 2.143 | 103 / 103 |

An isolated C++ control set each symbol's fact equal to its successor
and queried the root of every symbol in order, starting with a cold cache.
At 2,000, 4,000 and 8,000 symbols the original loop took 0.218, 0.955 and
3.973 CPU seconds. The encoder took 0.0011, 0.0024 and 0.0049 seconds.
All queries returned the last symbol. These timings exclude the cost of
constructing the chain.

The real controls showed no consistent speedup. Three-run median internal
times were 2.64 to 2.72 seconds on github_939, 4.66 to 4.50 on github_1068
and 2.78 to 2.83 on the ILP32 RERS Problem01_label20 induction run at k=1.
The verdicts were unchanged. Problem05_label20 reached the 75-second
measurement limit on both builds.

All 14 dump files matched byte for byte across github_939, github_1068,
32_floppy, incremental-26, assume_range_join_fail, assuming_memo_facts_false
and transitive_order_false. The native boolean_facts check switches between
two snapshots sharing links, changes the terminal fact, checks bounds on a
constant, and verifies that resolving an equality leaves its link intact.

Follow-up issues: none.
