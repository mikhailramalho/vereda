# Allocations whose failure only exits

Recorded 2026-12-03. Related issue: #758.

## Cause

uthash_SFH_test9-2 (ILP32, as its task says) stops at `--unwind 554`: the walk
alone runs past 180 s and 3.9 GB, where bound 553 takes 2.2 s in all. At 554
the table first grows, and the size of the new bucket array,
`2 * tbl->num_buckets * 16`, is read from the heap. It does not fold to a
constant, so `Walker::single` asks the solver whether the path is feasible,
a query as hard as the whole program: dumped, the size term is 13 MB of SMT.
It is built from `ite(malloc_succeeds#k, base#k, 0)` pointers. Every
insertion stores its malloc's result to a local or a field, then tests it
and exits on null. The test folds the pointer on the path, but the copy
already stored in memory keeps the ite, and every later load brings it back.

## Change

A failure that only reaches `exit`, `_Exit` or `abort` violates no property
unless one checks memory at exit (valid-memsafety and valid-memcleanup,
which #798's `exitsWithoutMemory` already excludes). `failureExits` finds
such calls, and `allocateHeap` gives them no `malloc_succeeds` symbol: the
call is taken to succeed, as under `--force-malloc-success` for that call
alone.

The rule holds only where the failure can do nothing else first. The call's
block must end in a branch on `result == null` (or `!=`) whose null side is
a bare exit block. Before it, the block may store the result and load it back
from the same address (the same value, or the same constant fields of loads
from the same alloca), load from allocas whose address never escapes, compute
values that do not use the result, and call ir's `__vereda_check_*`
functions, whose checks of other pointers the success path makes as well.
Once the result is stored, any other load rejects the call, since it could
read the result through another pointer. Any other call, side effect, or use
of the result or its test rejects it too.

## Measurement

LLVM 23.1.6, local machine, one core, one run each, `--unwind k` on the
task's ILP32 build (`-m32`), main at 57ddd0eb (with #798):

| bound | main | change |
|---|---|---|
| 400 | 1.50 s (walk 0.45 s, 405 symbols) | 0.50 s (walk 0.11 s, 2 symbols) |
| 553 | 2.20 s (walk 0.74 s, 559 symbols) | 0.60 s (walk 0.18 s, 2 symbols) |
| 554 | over 180 s, 3.9 GB | 0.60 s (walk 0.18 s) |
| 1001 | over 180 s, 3.9 GB | 27.7 s, VERIFICATION SUCCESSFUL |

Bounds up to 1000 fail only the unwinding assertion of the 1,000-insertion
loop; 1001 is the first bound that proves the task, whose expected verdict
is true. The two symbols left come from the bucket array the table's
creation allocates, whose block stores other fields before its test.

The default incremental run still stops at `--max-k-step` 384 with UNKNOWN,
below the 1001 the loop needs.

## Tests

`malloc_failure_exits.c` builds a 40-node list whose allocations are tested
at once, stored to a local and to the previous node's field, and expects no
symbol in the walk. `malloc_failure_exits_false.c` keeps the failure where it
matters: a dereference before the test, one through another pointer to the
field the result went to, an assertion on the failure side, and a leak at
exit under valid-memcleanup.
