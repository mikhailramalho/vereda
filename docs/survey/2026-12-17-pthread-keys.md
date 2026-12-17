# Thread-specific data and key destructors

Four pthread-divine checks stopped at `pthread_key_create`. The threaded
walker now writes the key through the ordinary memory model. It keeps a
guarded pointer for each key in the current thread and starts each thread
with null values. Key lifetimes span threads. Once all threads have been
walked, each use must follow a matching creation and precede deletion in
the sequentially consistent schedule. A possible invalid use makes the
encoding unavailable. Deletion itself never invokes the destructor.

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
| tls_basic | unreach-call | UNKNOWN | TRUE | 0.145 |
| tls_destructor_worker | unreach-call | UNKNOWN | FALSE_REACH | 0.065 |
| tls_destructor_worker | no-data-race | UNKNOWN | TRUE | 0.065 |
| tls_destructor_worker | valid-memsafety | UNKNOWN | TRUE | 0.083 |

The 74 focused thread regressions passed. Both pairs of safe and failing
tests agreed with native ASan and UBSan runs at both widths, including
variants exchanging worker return and `pthread_exit`. Each assertion
requiring one particular order has a counterexample in the model.
The native runs observed creation order. A separate use after deletion
gave UNKNOWN.

## Limits

The model assumes successful allocation with fresh opaque 32-bit keys
and successful assignment. It does not simulate resource exhaustion or
numeric key recycling. Dynamic destructor targets, creation during
cleanup, recursive thread exit and uses of keys whose creators have yet
to be walked remain outside the encoding.

Follow-up issues: #2118
