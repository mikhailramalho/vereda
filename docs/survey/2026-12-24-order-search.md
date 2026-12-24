# Reuse order searches when the target changes

The old cache kept the strongest path between the last pair of leaves, in both
directions. Even an inclusive query on a direct edge searched for a stronger
path through the rest of the graph. On a chain this cost quadratic time for
both adjacent queries and queries from the first vertex to each later one.

Keep a resumable traversal for each of the last two sources in each signed
and unsigned graph. Testing both directions of an equality can then leave
both searches available. Stop as soon as a sufficient path is known. A node
can enter the frontier once through an inclusive path and once more through
a strict path. Any suffix of a strict path remains strict, so dropping a
weaker arrival loses no proof. A search takes O(V + E) total work across
queries while resident, with O(V) extra space. Changing sources may evict
a search, and adding any edge invalidates both searches in that graph.

## Measurements

GCC release build against LLVM 23, compared with d403524df. Build a chain of
unsigned 32-bit symbols with one inclusive edge between each pair of neighbors.
Prebuild the N - 1 queries, then time only the calls to `Terms::orderTruth`.
Median CPU milliseconds across three runs follow. Both builds answered every
query true and retained zero additional terms.

| Symbols | First to each, main | First to each, new | Adjacent, main | Adjacent, new |
|---:|---:|---:|---:|---:|
| 2,000 | 395 | 0.55 | 202 | 0.30 |
| 4,000 | 1,564 | 1.49 | 838 | 0.95 |
| 8,000 | 6,785 | 3.38 | 3,570 | 1.96 |

A separate local check used 100 random 21-vertex graphs with 45 successive
edge insertions each. After each insertion it compared both query strengths
in both directions for every vertex pair with transitive closure computed
on two copies of the graph, one before and one after taking a strict edge.
All 7,938,000 answers matched, including cycles and self queries.

For 58 loop-zilu inputs (32-bit unreach-call with k-induction through k=1)
and five order regression tests at both pointer widths, candidate lists and
all 96 emitted SMT files matched byte for byte. Outcomes matched in all 68
pairs, including a shared 15-second timeout on benchmark29_linear. CTest
selected 1,638 order, comparison, range, overflow and related regressions.
1,395 passed and 243 skipped, with no failures.

## End-to-end controls

For a C version of the chain, assume each neighbor relation before asserting
that the first unsigned value is at most each subsequent value. Five alternating
pairs on one CPU gave these median times in seconds, including compilation in
wall time. The branch control runs 5,000 nondeterministic branches checking
the same transitive relationship. All verdicts matched.

| Input | Walk main | Walk new | Wall main | Wall new |
|---|---:|---:|---:|---:|
| Chain 1,000 | 0.239 | 0.117 | 1.108 | 1.007 |
| Chain 4,000 | 3.123 | 0.925 | 5.613 | 3.310 |
| Branches | 0.340 | 0.286 | 0.606 | 0.508 |
| github_939 | 3.254 | 3.196 | 5.512 | 5.414 |

Three additional alternating pairs on the shared host gave median wall times
of 6.51 to 6.11 s for array_4.i and 1.01 s on both builds for 27_exStbFb.
The measurable gain is on long chains. The controls give little evidence of
a broader speedup.

Follow-up issues: none
