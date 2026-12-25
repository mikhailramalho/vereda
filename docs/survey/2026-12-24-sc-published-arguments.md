# Forward initialized bytes of read-only thread arguments

The first six pointer publication queries at bound three succeeded in
the three pthread-divine barrier tasks. The next query tried to prove
the worker index in `post[tid]` was in bounds. Reordering the obligations
only moved the stall to the validity of a mutex pointer. Both the index
and the pointer came from a stack record filled by the entry thread
before creation.

## Why these bytes are fixed

Follow the stack address through displacements and direct parameter
passing, including the worker argument. Refuse forwarding if that
address escapes, if an indirect use is unresolved, if any callee writes
through it, or if a direct store is reachable after a publishing create.
The pointee of a pointer in the record may still change. Only the
pointer bytes themselves are candidates.

For each concrete byte address, remember the latest pre-spawn store
event. Require its guard under the read or its worker creation. A
symbolically addressed write to the object drops this information.
Every byte of the load needs a certificate. Retain the original events,
clocks, provenance and lifetime, bounds and race checks in either case.

## Measurements

Local Release, LLVM 23.1.6 and Bitwuzla 0.11.1. The baseline was main
`bb126f7a5` with #2636 (`b5f538656`) applied. Both builds used the
32-bit no-data-race wrapper with incremental BMC and k-induction. The
baseline exceeded 100 seconds during the walk at k = 3 in every case.
All three then reported the expected FALSE_DATARACE at k = 3.

| Task | Walk at k = 3 (s) | Total (s) | Peak MB |
| --- | ---: | ---: | ---: |
| barrier_3t | 38.71 | 51.88 | 273 |
| one_time_barrier_3t | 8.75 | 19.73 | 184 |
| one_time_barrier_twice_3t | 8.40 | 12.46 | 165 |

The reusable barrier reports the write of a return value into `sig1`
and another worker reading it after the barrier. The other two report a
read of `seen` outside the mutex against a locked increment. The wait
reduction in #2636 is necessary to reach these queries on the originals.

The new record-array control passed and both the conditional initializer
and the synchronized post-spawn update reached the expected assertion.
Native ASan and UBSan replays exited with 0, 42 and 42 respectively.

Follow-up issues: none
