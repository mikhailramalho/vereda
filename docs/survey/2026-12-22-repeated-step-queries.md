# Repeated inductive step queries

In the last nightly (60 s) all 18 `uthash_*_test10-{1,2,3}` valid-memsafety
tasks (expected FALSE, valid-memtrack) timed out. On current main they give the
right FALSE_MEMTRACK, but only after 32 to 49 s, too close to the limit.

## Cause

The leak needs the first loop of test10 to finish its 1000 iterations, so the
base case climbs the bounds 1, 3, 5, ... up to 1001. Each bound also runs the
inductive step of the blocked loop. For `uthash_BER_test10-1` the sums over the
run are 3.6 s of base walks, 2.0 s of base solves, 2.7 s of step walks and
25.0 s of step solves, out of 35.5 s.

The step that never closes belongs to the four-iteration key-hash loop after
the insertion loop. That loop has a constant trip count, so the step walks it
exactly, and the insertion loop before it becomes an arbitrary transition. The
step's formula therefore does not depend on the bound: its SMT dump is the same
14,520 bytes at k = 1, 3, 101 and 501. It is one Bitwuzla query of about 50 ms
that is satisfiable every time (a leak at the `exit(-1)` after a failed
`malloc` inside the havocked transition), and it was solved again at each of
the 500 bounds.

## Change and soundness

An inductive step that ends inconclusive in its first round, without any
refinement, now remembers its walk's sizes (checks, symbols, objects,
historical objects), its candidate hypotheses and whether it checked properties
first. When a later bound's step walk matches those, the driver hashes the
formula it would solve: the solver's assertions, the pending layout
separations and each check's claim as the solver sees them. Hashing asserts
nothing, so a step that is solved after all solves the same query as before. The first match only records the hash and solves as before; a
later step with the same hash ends inconclusive without solving. A
retried round, a reused inner transition, sampled inputs, witness replay and
the SMT dump modes never take or record this shortcut.

Treating a step as inconclusive is always sound: it never proves a property and
never claims a violation, so the base case alone still decides. The same
formula under the same hypotheses makes the same solver calls, so the skipped
query could not have given another answer; a hash collision could only lose a
proof, never give a wrong verdict.

## Measurements

The 54 uthash valid-memsafety tasks, 60 s each, through
`vereda-wrapper.py --incremental-bmc --k-induction`:

| tasks | count | correct before | correct after | wall before (s) | wall after (s) |
|---|---|---|---|---|---|
| test10 | 18 | 18 | 18 | 31.6 to 48.6, sum 701 | 8.6 to 14.6, sum 199 |
| test7 | 12 | 12 | 12 | sum 230 | sum 85 |
| test9-1 | 6 | 6 | 6 | sum 154 | sum 92 |
| test9-2 | 6 | 6 | 6 | sum 155 | sum 90 |
| nondet test3-1 | 6 | 0 | 0 | timeout | timeout |
| nondet test4-2 | 6 | 0 | 0 | timeout | timeout |

No verdict changed; total wall time fell from 1,961 s to 1,186 s. Per test10
task:

| task | before (s) | after (s) |
|---|---|---|
| BER_test10-1 | 37.3 | 9.2 |
| BER_test10-2 | 38.2 | 9.9 |
| BER_test10-3 | 32.2 | 11.0 |
| FNV_test10-1 | 31.6 | 10.3 |
| FNV_test10-2 | 36.7 | 13.3 |
| FNV_test10-3 | 36.8 | 13.2 |
| JEN_test10-1 | 45.8 | 14.1 |
| JEN_test10-2 | 45.7 | 14.5 |
| JEN_test10-3 | 48.6 | 14.6 |
| OAT_test10-1 | 38.5 | 12.8 |
| OAT_test10-2 | 39.3 | 10.3 |
| OAT_test10-3 | 39.5 | 10.0 |
| SAX_test10-1 | 38.7 | 8.9 |
| SAX_test10-2 | 38.8 | 9.1 |
| SAX_test10-3 | 38.7 | 9.9 |
| SFH_test10-1 | 37.4 | 8.6 |
| SFH_test10-2 | 38.7 | 9.5 |
| SFH_test10-3 | 38.9 | 9.7 |

The trackers do not run k-induction and do not reach the changed code:
`esbmc/32_floppy` took 61.5 and 47.9 s before against 70.0 and 43.0 s after
(the spread is load), `esbmc-unix2/27_exStbFb` 1.1 s on both.

## What remains: nondet test3-1 and test4-2

These twelve tasks still time out in the first bounds. At k = 1 the base walk
takes 0.08 s (137 checks, 5 symbols, 8 objects) and builds a 500 KB formula
with 128 byte arrays, 1,588 stores and 1,792 selects over 13 declared
constants. The first joint query takes 10 s, all of it inside Bitwuzla: CaDiCaL
search 70 % (variable elimination in inprocessing 29 %) and preprocessing 11 %.
At k = 3 single claims take up to 17 s (the NULL-pointer claim of the
`HASH_FIND` bucket access), and memory reaches 239 MB after the first solve.
The cost is the base encoding of the hash table under a nondeterministic loop
bound, not repeated work, so it needs its own change.

Follow-up issues: #2458
