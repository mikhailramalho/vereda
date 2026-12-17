# Thread-specific data and key destructors

Four pthread-divine checks stopped at `pthread_key_create`. The threaded
walker now writes the key through the ordinary memory model. It keeps a
guarded pointer for each key in the current thread and starts each thread
with null values. Key lifetimes span threads. Once all threads have been
walked, each use must follow a matching creation and precede deletion in
the sequentially consistent schedule. A possible invalid use makes the
encoding unavailable. Deletion itself never invokes the destructor.

Each creation chooses zero, EAGAIN (11) or ENOMEM (12). Only success
writes the destination and starts a key lifetime. Each assignment
chooses zero or ENOMEM and updates the association only on success.
These positive errors are returned directly. Both calls use the same
choice for the return value and the effect of that invocation.

A worker return or `pthread_exit` starts cleanup before the thread ends,
so a join observes callback effects. Ordinary return from main ends the
process without cleanup. Each pass chooses a permutation of keys with
destructors. At each turn the walker tests liveness and the current
value, clears a non-null association and calls the destructor with its
old value. This lets a callback inspect or change another association.
Reassignment can trigger another pass, up to the Linux limit of four.

## Results

All four ILP32 checks finished within the 60 second limit.

| Task | Property | Before | After | Seconds |
| --- | --- | --- | --- | --- |
| tls_basic | unreach-call | UNKNOWN | FALSE_REACH | 0.083 |
| tls_destructor_worker | unreach-call | UNKNOWN | FALSE_REACH | 0.036 |
| tls_destructor_worker | no-data-race | UNKNOWN | TRUE | 0.038 |
| tls_destructor_worker | valid-memsafety | UNKNOWN | TRUE | 0.055 |

The last three results agree with the expected verdicts. The first
differs from the expected TRUE. The source asserts success for creation
and both assignments. The trace reaches the first error check with
ENOMEM from creation. Native ILP32 execution passed normally and reached
the error when a linker wrapper forced either creation error or ENOMEM
on the second assignment. Benchmark metadata is unchanged.

All 397 focused thread and SC regressions passed.
All eight TLS fixtures agreed with native ASan and UBSan runs at 32 and
64 bits. The three failure-only tests passed with ordinary calls and
failed at the intended assertion with each corresponding error forced.
The safe fixture checked private and shared output preservation and
confirmed that after a failed replacement both the getter and destructor
saw the old value. Order and iteration tests assume successful calls
explicitly. The existing setup regression now proves that creation
returns only one of the three permitted codes.

## Limits

Successful creations receive fresh opaque 32-bit keys. The model does
not recycle numeric identities. Dynamic destructor targets, creation
during cleanup, recursive thread exit and uses of keys whose creators
have yet to be walked remain outside the encoding.

Follow-up issues: #2118
