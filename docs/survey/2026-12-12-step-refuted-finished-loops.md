# Step-refuted candidates at loop retirement (#1267)

Across all 199 unreach-call tasks in the six suites, **zero** logged a
step-refuted candidate whose loop the base case subsequently retired.
Thirteen tasks logged at least one step drop. Only one logged a loop retirement.

| Task logging retirement | Loop | Base bound | Step drops in this run |
|---|---:|---:|---|
| `loop-invgen/id_build.i.v+lhb-reducer` | 1 | 1 | All after retirement |

A base case that answers the whole program returns directly and has no later step to strengthen.

## What the driver checks

The candidate analysis proposes header predicates. Each step has its own list,
and a refutation removes a predicate from the active hypotheses before retry.
The driver propagates list changes to the other steps. A separate suspension
path can retry candidates after an inner-loop transition changes.

For original proposals, the base walk keeps its own list throughout. It checks
guarded violations at header visits, including the exit visit, without assuming
the candidate. Skipping visits through a summary invalidates the corresponding
evidence. Once the loop's completion obligations hold and its predecessors have
retired, the driver records which candidate obligations returned `Holds`.
Retirement filters the step lists and invalidates cached steps. Filtering cannot
put a previously erased predicate back. Proposals generated lazily by the steps
can also lack a corresponding all-visits base obligation. A step refutation or
a successful prefix check alone supplies no basis to assume such a proposal.

## Measurement

Enumerate every YAML in the six families at SV-Benchmarks revision
`7512b3bc770` with an unreach-call property. Run main (`bd20445e`) with that property's file, input and data model,
`--incremental-bmc` and `--k-induction`, each run with a 60-second limit
including compilation, two at a time. Answer time sums front-end wall time over
SUCCESSFUL and FAILED verdicts.

| Family | SUCCESSFUL | FAILED | UNKNOWN | Timeout | Tasks with step drops | Tasks with retirement | Answer time (s) |
|---|---:|---:|---:|---:|---:|---:|---:|
| loop-invgen | 25 | 1 | 0 | 3 | 9 | 1 | 55.184 |
| loop-lit | 24 | 0 | 0 | 8 | 0 | 0 | 6.718 |
| loop-new | 4 | 0 | 0 | 7 | 0 | 0 | 0.804 |
| loop-acceleration | 20 | 18 | 0 | 5 | 1 | 0 | 17.478 |
| loops-crafted-1 | 28 | 4 | 0 | 23 | 2 | 0 | 198.506 |
| nla-digbench | 0 | 3 | 0 | 26 | 1 | 0 | 10.985 |
| Total | 101 | 26 | 0 | 72 | 13 | 1 | 289.675 |

All 127 answers agree with the YAML expectations. The 72 timeouts count
only events observed within 60 seconds. With no qualifying task, there was
no driver change to compare and no new regression twin.

Follow-up issues: none; #1267 has no task to gain in these six suites within 60 s.
