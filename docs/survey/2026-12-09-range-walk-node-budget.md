# A node budget for range walks under path facts (#1233)

## What was measured

`Terms::shapes` and `Terms::srange` keep their results under a path's facts
only for one query, and followed every operand but an ite without limit. So
each comparison on a value built in N steps walked all N. The probe is

```c
unsigned s = 0;
for (int i = 0; i < N; i++) { s += __VERIFIER_nondet_uint(); if (s == 12345u) return 1; }
```

with `--unwind 100000 --no-unwinding-assertions --no-summarize-array-loops`.
A profile at N = 1000 gave `Encoder::known` 41%, `srange` 14%, `Terms::node`
11%, `shapes` 10%, `rangeOf` 5%: all of it the two walks, which ask `known`
at every node.

## What changed

`lookInto` now counts every term whose unseen operands a walk under known
goes into, not only ites, and stops after 256 (`MaxKnownNodes`) per query,
range's walk and srange's each. Past that a term takes its range as on
every path, which is kept for good, met with what known says of the term
itself, exactly as an ite past the 32 of #594 does. The every-path range
contains the path's, so this is sound. `learnPhiRange` returns as soon as
its hull is full width instead of asking for the remaining arrivals' ranges.

## Numbers

Walk time on a loaded machine, one core; solve time is 0 s and peak memory
is the same before and after (48 MB at N = 2000).

| N     | before  | after   |
|-------|---------|---------|
| 500   | 0.61 s  | 0.49 s  |
| 1000  | 2.49 s  | 1.18 s  |
| 2000  | 10.5 s  | 2.58 s  |
| 4000  | 67.0 s  | 5.50 s  |
| 8000  |         | 11.4 s  |
| 16000 |         | 23.5 s  |

Before, the time grows 4x or more per doubling; after, 2.1x.

## What it costs

A fold is lost when the only fact that decides a comparison sits more than
256 terms below it. `tests/vereda/range_walk_budget_safe.c` is that case: a
bound on the first of 400 terms of a sum. Before, the walk folded the final
comparison (0 checks, 0.15 s); now the solver proves it (1 check, 5.8 s of
solving). The verdict is the same. The whole Vereda suite (3,679 tests)
passes.

## trex01 is not this

`tests/esbmc-k-induction/trex01.c --k-induction` has the same profile
(`known` 21%, `node` 17%, `shapes` 13%, `srange` 10%), but the budget does
not change it: to bound 200 the walk takes 31 s before and after, with the
same verdict (UNKNOWN), symbols and memory. Counting the walks to bound 150
gave 440,000 queries, each computing about 35 range and 24 srange nodes, so
no query is deep: the ite budget of #594 already cuts them. The time is the
number of queries (about 4,500 per bound at bound 150, about 30 per loop
iteration, growing with the bound) times a cost per node of about 600 ns,
most of it the lookup of the node's facts in the trie, which `rangeOf` and
`srange` each do for the same node. And incremental BMC walks every bound
from 1 to 384 again.

Follow-up issues: trex01's walk time is the count of short range queries
per loop iteration (`narrow`'s `now()` clears the scratch per call, and
`learn` asks several times for one condition) and the repeated
`Encoder::known` lookups per node, not their depth; reducing either is not
done here. The node budget could also keep a fold it now loses by looking
up known facts below the cut, which is not done either.
