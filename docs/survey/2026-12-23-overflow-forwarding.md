# Reaching inputs for overflow checks

On 734835047 the distance between a store and its reload determined whether
IR preparation forwarded that store into a checked addition. The test keeps
the cell in memory using a reader and adds the reload to a value masked to
seven bits, in a million-iteration loop. The reader does not write the cell.

With `--property no-overflow --max-k-step 1`, seven local runs per build
gave these median verifier times. All patched checks settled before walking.

| Intervening reader calls | Baseline | Forwarding index |
| --- | --- | --- |
| 31 | TRUE, 9 ms | TRUE, 8 ms |
| 32 | UNKNOWN, 11 ms | TRUE, 9 ms |
| 33 | UNKNOWN, 11 ms | TRUE, 8 ms |
| 100 | UNKNOWN, 11 ms | TRUE, 8 ms |

Peak memory was 31 MB on the proofs and 38 MB on the inconclusive controls.
The test with a transitive writer still reports FALSE_OVERFLOW. Of 305
focused overflow and settling tests, 270 passed and 35 skipped.

Group the existing eligible globals' accesses and their possible writer
calls by block and object. Binary search finds the last prior event and
the last indirect-call barrier in the load block. Upstream queries need
only the tail of each list and stop at joins. Only reachable blocks are
queried, ruling out a cycle of single-predecessor blocks. This trades
index storage and sorting for avoiding an arbitrary instruction cutoff.
Eligibility and writer checks still apply even to the most distant event.

Follow-up issues: none.
