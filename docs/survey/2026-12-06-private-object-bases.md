# Private objects' bases in the symbolic base table (#848, #689)

`Memory::base` decodes a pointer whose object id is symbolic through the
`bases` array, but only exposed objects had their row pinned
(`bases[id] == base`). A pointer to a private object stored through a
conditional destination loads back with a symbolic id, and the solver could
then pick any value for that object's row: #848's Memory API test found a
model with the right object id and offset 31 instead of 0. No C program is
known to give a wrong verdict from it.

## The change

Every object's row is pinned once its address exists: in `allocate` and
`ensureLayout` when the table exists, and, when the table is created, for
the objects already laid out. Objects not laid out yet stay unplaced, so
deferred layout keeps its savings.

API tests in `tests/memory_pointer_context.cpp`, at 32 and 64 bits, fail on
main and pass with the fix. They cover private-pointer decoding, snapshots,
unrelated writes, overlapping destinations, eager and deferred addresses,
and the reuse of an unobserved allocation's id after rollback, each with a
satisfiable control so that a proof cannot be vacuous.

## Measurements

Benchmark box, main 4abdd3d1 against this change. Verdicts are the same on
every task.

| Set | Result |
|---|---|
| 33_s3_srvr_blast_04, 32_floppy, 27_exStbFb (3 runs) | 33_s3 72.5 → 72.2 s; 32_floppy 35.4 → 25.4 s, 1,525 → 1,235 MB; 27_exStbFb 30.5 → 46.3 s, 823 → 1,299 MB |
| 18 unreach-call tasks, 180 s (3 runs) | 18 of 18 correct on both; times within noise |
| 701 valid-memsafety tasks, 120 s (1 run) | 616 correct on both; CPU 958.7 → 956.9 s on the 619 with the same verdict |

27_exStbFb is the one cost: its solve goes from 29.8 to 45.5 s, with the
walk unchanged, so the cost is in the solver's work on the added rows. Why
this task and not the others is not known yet.

## Rejected: batching #689's conditional stores

#689 is the cost of `Memory::writeByte` splitting a store through a
conditional constant destination (`s` or NULL after a failed malloc) and
guarding each side's old bytes, which `Memory::storeBytes` repeats per byte.
A version that batched the data arrays, kept the guarded provenance in the
byte cache and kept each object's storage, passed its API checks but doubled
the time on 33_s3_srvr_blast_04 (166 → 332 s CPU, 1.29 → 1.58 GB, two pairs
in opposite orders on the shared machine, the same verdict). It was removed.
Moving provenance guards into array choices instead can hide lost
allocations, and promoting shared objects can expose stale provenance after
a later cache flush. Under valgrind and ASan, the program's write through
NULL never returns (SIGSEGV), so the existing verdicts, which read the
written value back, stay as they are.

#689 stays open for the cost.
