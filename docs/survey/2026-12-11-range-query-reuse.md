# Reusing complete range queries under unchanged facts (#1257)

## Remaining work after #1512

The starting revision is 253054aa0, which already contains #1512. A constant
queried by narrow no longer clears scratch, and the root's fetched fact is
shared between its unsigned and signed range calculations. Nonconstant roots
still clear scratch on every call. Descendant fact lookups and repeated complete
queries remain: learn can ask about the same term several times without changing
its facts.

A pinned cycle profile of trex01 through bound 200 attributes 17.72% to
Encoder::known, 16.85% to Terms::node, 14.50% to shapes, 9.40% to srange,
7.41% to assumed and 7.38% to rangeOf (self time). Thus the original diagnosis
still applies to nonconstant roots, but the constant clear and the root's
unsigned/signed duplicate fact lookup were already fixed. Current main reports
that the inductive step is unavailable for this example and resumes incremental
BMC at each bound; these measurements are those BMC walks under --k-induction.

## Exact reuse

NarrowMemo keeps completed root Bounds and fetched facts, including absent
facts, keyed by term identity. Encoder retains the persistent facts snapshot
and advances a version whenever its root identity changes. Holding the snapshot
makes subsequent trie writes use copy on write, so even mutations within narrow's
set callback are detected before the next query. A different path, a restored
snapshot and equality changes all invalidate reuse. Adding a global symbol bound
has its own version and invalidates the memo too. There is no eviction budget,
new walk budget, depth cutoff, timing switch or solver change.

The version is checked before each root query, rather than only on entry to
narrow: set can change facts between two literals of one condition. Without a
caller-owned memo, narrow uses a local memo and conservatively invalidates it
after each set. Descendant unsigned and signed walks share the fact memo, so a
term's present or absent fact is fetched once per version.

Operand scratch is deliberately kept separate from completed answers. A scratch
entry can save node budget for another operand; carrying it into a different
root query could therefore change the old answer. Every uncached nonconstant
root still starts with fresh scratch and exactly the old traversal and budgets.
A cached nonconstant root retains scratch when its recorded generation is still
current under the same facts. When another query or a facts change replaced it,
it clears scratch and records the new generation, so Encoder::assuming cannot
accidentally accept ranges for another path. Only completed root answers survive
that invalidation. Constant roots retain the existing scratch-free behavior.

## Measurements

Times come from a shared machine and are guides.
No task sweep was run. Temporary counters were removed from the final change.
A final counter run after the scratch-retention refinement reproduced every
per-bound snapshot below exactly. Counters cover narrow root computations,
including constant roots, and total
uncached unsigned/signed walker node visits across all range callers. A visit
counts a pending node again when its operands finish; these are traversal work
counts, not distinct DAG nodes or the older survey's computed-node metric.
The counters are cumulative in a retained walker; per-bound counts below are
the differences between adjacent snapshots.

| Through bound 200 | Starting revision | Changed |
| --- | ---: | ---: |
| Instrumented walk seconds | 27.063 | 22.891 |
| Completed narrow root computations | 425,064 | 252,732 |
| Unsigned node visits | 45,595,483 | 36,862,219 |
| Signed node visits | 31,462,798 | 22,539,816 |
| Verdict | UNKNOWN | UNKNOWN |

| Bound | Root computations before / after | Unsigned visits before / after | Signed visits before / after |
| --- | ---: | ---: | ---: |
| 50 | 1,124 / 662 | 80,652 / 63,496 | 63,081 / 45,249 |
| 100 | 2,124 / 1,262 | 221,432 / 178,476 | 154,931 / 110,999 |
| 150 | 3,124 / 1,862 | 363,982 / 295,226 | 246,781 / 176,749 |
| 200 | 4,124 / 2,462 | 506,532 / 411,976 | 338,631 / 242,499 |

A serialized clean pair from the same starting revision, with no build running,
takes 25.506 seconds before and 22.123 seconds after (13.3% less walk time).
Both return UNKNOWN, with 4 final checks and 807 symbols. Reported verifier total
time is 25.597 / 22.222 seconds; peak memory is
172 / 179 MB. These shared-machine timing and peak-memory differences are guides.

## Correctness checks

A temporary equivalence build recomputed all 172,332 cache hits with fresh
scratch and direct known lookups through bound 200. Every complete Bounds
answer agreed, and its query and node counts matched the baseline exactly.
That instrumentation was removed before the final build.

The signed_ranges C++ unit reproduces repeated queries cheaply. It checks no
additional fact lookups on a repeated root, one lookup per term and version,
changed and removed facts, global symbol bounds, and mutation inside set.
The unit also checks that a repeated root keeps valid scratch, while an
intervening query forces generation invalidation. A 400-node chain checks that
a reused completed answer agrees with a fresh query
past the existing operand budgets, with a different root queried in between.
The existing tests also cover conflicting constant facts and the observable
budget effect of constant scratch entries. No C regression is added, so native
C sanitizer validation is not applicable.

The clean full Ninja build passes. The five focused tests (signed_ranges,
symbolic_remainder_ranges, condition_literals, given_open_query and given_bounds)
all pass, including the final scratch-generation assertions. The requested
vereda suite halves pass under the 295-second KILL timeout and ten workers:

```text
-I 1,,2
100% tests passed, 0 tests failed out of 2434
vereda    = 1291.96 sec*proc (2434 tests)
Total Test time (real) = 131.97 sec

-I 2,,2
100% tests passed, 0 tests failed out of 2434
vereda    = 951.13 sec*proc (2434 tests)
Total Test time (real) =  97.90 sec
```

Of 4,868 registered invocations, 4,858 pass and ten are skipped. The regression
harness checks recorded verdicts as well as expectations; it reports no verdict
changes. Skipped invocations are not successful validations of their intended
properties. No fresh full baseline-suite run was performed, and trex01 remains
UNKNOWN at bound 200.

Follow-up issues: #1257 stays open for what remains, reuse across changed facts and across the growing expressions of incremental BMC; the operand budgets are unchanged.
