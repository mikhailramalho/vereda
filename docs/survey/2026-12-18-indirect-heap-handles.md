# Joining and detaching through heap nodes

The four missing-provenance cases from #2152 use a table of pointers or
a linked list. Each create writes directly into a heap node. Loading a
pointer from shared memory leaves the identity of that node symbolic until
the sequentially consistent memory constraints are available.

An indirect handle load used only by join or detach may now select a heap
cell if an enabled create wrote that exact address before the load. The
existing heap audit excludes ordinary writes to the handle, and shared
access checks still cover aliases, bounds and lifetime. Matching the
numeric worker ID alone would admit arbitrary bytes from malloc. A loop
may read its first node directly and later nodes through a link, so every
execution of the load must pass the check.

The reduction still requires a direct lifecycle use. General numeric uses
and arbitrary copies into heap storage remain outside this rule.

## Replaying the four affected SV-Benchmarks tasks

On main at `68272671f`, all four ILP32 runs stopped with
`pthread_join handle lacks create provenance`. With the same inputs,
properties and explicit unwind bounds, the patched release build gave
the following results. Times are Vereda's reported total seconds.

| Input | Property | Unwind | Result | Seconds |
| --- | --- | ---: | --- | ---: |
| pthread-race-challenges/per-thread-struct-tid.i | no-data-race | 2 | UNKNOWN | 0.47 |
| pthread-race-challenges/per-thread-struct-tid-join.i | no-data-race | 2 | UNKNOWN | 0.57 |
| pthread-thread-pool/byte-counter.c | no-overflow | 4 | FALSE_OVERFLOW | 8.75 |
| pthread-thread-pool/slot-table.c | valid-memsafety | 4 | FALSE_DEREF | 69.30 |

Both table cases allow an unbounded number of workers. Their remaining
diagnostic is incomplete finite thread-program coverage. Both list cases
reach the expected failure with four workers. The slot-table run exceeded
the nightly 60-second budget, spending 19.31 seconds walking and 49.97
seconds solving. The explicit-bound results do not imply nightly verdicts.

The regression pairs cover both pointer widths, including a guessed
numeric identity in the second node, a conditionally uninitialized cell
and a join after detach. Native ASan and UBSan runs reached the error hook
for the failing list example and exited normally for the other examples.
Native paths avoid the deliberately invalid lifecycle operations.
