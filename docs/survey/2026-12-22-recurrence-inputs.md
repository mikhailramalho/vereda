# Reuse recurrence inputs and propagate switch defaults once

Walk only the blocks in a loop when collecting steps. Sort by function
order so the order of composed effects stays stable. Group loads and stores
by global for initializer queries and remember the first eligible store in
each callee. Resolve formal arguments separately at each call.

The closure pass identifies counter PHIs once. On a switch default it
intersects exclusions in case order before propagating the final restriction
through copies of the symbolic input. Each equality branch still forks
from the original state.

Three paired local Release runs on 76baac707 measured these medians.

| Direct probe | Main | Patch |
|---|---:|---:|
| Six additional recurrence passes over 900 loops adding four to distinct globals | 382 ms | 10.9 ms |
| Fifty closure attempts on 110 switch cases sharing 90 snapshots | 205 ms | 124 ms |

The first probe yielded 900 candidates per pass on each build. Both
builds declined the second proof. The focused CTest run passed 272 and
skipped 33. The rebuilt invariant-candidate test passed separately.

A separate Andersen prototype iterated the difference of sparse object
bitmaps. Five graph builds with 390 overlapping joins took 190 ms on both
builds. Keep insertion order and avoid the reverse index.

Follow-up issues: none.
