# Thread-specific data and key destructors

Four pthread-divine checks stopped at `pthread_key_create`. The threaded
walker now writes the key through the ordinary memory model. It keeps a
guarded pointer for each key in the current thread and starts each thread
with null values. Key lifetimes span threads. Once all threads have been
walked, each use must follow a matching creation and precede deletion in
the sequentially consistent schedule. A possible invalid use makes the
encoding unavailable. Deletion itself never invokes the destructor.

The glibc model chooses the lowest free slot in a table of 1024 keys.
At each creation the chosen slot must be free, with exactly that many
live slots below it. These constraints use SC clocks across threads. A
single creator before any possible deletion only needs a running count.
A full table returns EAGAIN without touching the destination. Each
successful creation starts a new generation, even when it reuses the
same numeric slot. Values and destructor eligibility belong to that
generation.

Each thread has 32 embedded entries. A non-null assignment to a higher
key can return ENOMEM only when it needs a new block of 32 entries.
Null stores do not allocate. A successful allocation survives key
deletion until thread exit. Failure leaves the association unchanged.
Allowing arbitrary resource errors at every call had incorrectly made
the first key fail in tls_basic. Permanently unique slots had hidden
the reuse counterexample.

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
| tls_basic | unreach-call | UNKNOWN | TRUE | 0.122 |
| tls_destructor_worker | unreach-call | UNKNOWN | FALSE_REACH | 0.043 |
| tls_destructor_worker | no-data-race | UNKNOWN | TRUE | 0.046 |
| tls_destructor_worker | valid-memsafety | UNKNOWN | TRUE | 0.061 |

All four results agree with the expected verdicts. At both widths,
with and without k-induction, the delete-and-recreate example reaches
its error, while first-key assignment and tls_basic are safe. Concurrent
creations yielded distinct live slots and either relative order.

All 399 focused thread and SC checks passed.
All ten TLS tests agreed with native ASan and UBSan at both widths.
The failure cases include real table exhaustion and a linker wrapper
forcing ENOMEM on the first non-null write to a missing block. The
safe controls check output and association preservation, null stores,
block retention across deletion, generation isolation and cleanup.
The setup regression proves that creation in an empty table succeeds.

## Limits

The allocation model starts with an empty user key table and treats
each creation as one SC operation. Dynamic destructor targets, creation
during cleanup, recursive thread exit and uses of keys whose creators
have yet to be walked remain outside the encoding.

Follow-up issues: #2118
