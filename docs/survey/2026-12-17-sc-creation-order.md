# Use guarded thread creation order in SC read-from

After merging 86675e15a into 51d983659, run 50155084501 on d6056d52e
reported wall seconds of 0.63 to 3.17 for the failing heap forwarding
case and 0.74 to 4.32 for the safe case. Final solve times changed by
at most 0.03 seconds. The SC encoder was unchanged across the merge.

Instrument each walker solver call. Each case still made one query for
admission of shared storage and synchronization. On the merged version
it took 7.20 and 9.77 seconds respectively in a diagnostic run.
Walk times on the first parent were 0.88 and 6.85 seconds, so the
safe case was already slow. The earlier heap-only rank experiment
with distinct ranks cut the failing case to 0.80 seconds of query time
but the safe case exceeded 50 seconds. Keep the tagged clocks.

The creator cannot observe a write by its child before or at the
creation clock. Conversely, an enabled write by the creator through
that clock precedes child reads. Use the first fact to remove candidates
and the second to omit a comparison in the lower bound on the source.
Program order gives both facts only in conjunction with the creation
edge. That edge is conditional on the first child event. Check that the
child access guard implies the first event guard before using the edge.
An inconclusive implication leaves the candidate and comparison intact.
A ledger test covers both directions at the create clock with the edge
active and inactive.

## Heap forwarding

Compare 86675e15a with the change on d6056d52e. Use five serial rounds
with alternating version order, the fixture flags and one admission
query per walk. Times are medians in seconds. Wall includes compilation.

| Case | Main query | Changed query | Main wall | Changed wall |
| --- | ---: | ---: | ---: | ---: |
| Failing | 0.887 | 0.628 | 1.107 | 0.907 |
| Safe | 0.877 | 1.324 | 1.408 | 1.709 |

The safe case remains slower than main. Both verdicts matched in every
round. Each case retained 43 instruction clocks. Pairwise conflict
constraints fell from 336 on main to zero with tags. Creation order
reduced source choices from 408 to 312 and lower bounds from 360 to 264.

## Paired sample

Repeat the ILP32 unreach-call sample at unwind three with a 240 second
limit. Run seven pairs in parallel with one version at a time per task
and alternate which version goes first. Report wall seconds including
the front end and count constraints generated before simplification.

| Task | Main | Changed | Main pairs | Changed pairs | Choices | Bounds |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Goblint 13-privatized 52 | 0.31 | 0.31 | 0 | 0 | 0 | 0 |
| mix001.oepc | 77.89 | 62.89 | 705 | 0 | 1015 | 781 |
| mix001.opt | 41.16 | 41.95 | 390 | 0 | 652 | 465 |
| mix002.oepc | 67.58 | 48.87 | 438 | 0 | 639 | 463 |
| mix002.opt | 53.06 | 48.25 | 390 | 0 | 650 | 464 |
| mix003.oepc | 48.15 | 34.35 | 437 | 0 | 637 | 462 |
| mix003_power.opt_pso.opt_rmo.opt_tso.opt | 44.16 | 49.85 | 389 | 0 | 648 | 463 |

Goblint 52 remained unknown with incomplete finite coverage. All six
mix variants still failed as expected. Four ran faster and two slower.
The 2,749 pairwise constraints stayed eliminated. Choices and source
bounds were unchanged in these seven cases.

Follow-up issues: none
