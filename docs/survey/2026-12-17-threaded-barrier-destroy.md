# Barrier destruction in threaded programs

For #2072, I ran the 46 ReachSafety-Concurrency tasks that ESBMC solves
and an older nightly left UNKNOWN, at 60 seconds each, with unreach-call
and each task's data model. Main (ce79b4742) still returns UNKNOWN on 13
of them, plus stack-2, which finds its violation only after the limit.

The front end marked `pthread_barrier_destroy` as an excluded operation,
so any threaded program that destroys a barrier lost the thread
encoding. phase-sum is one: with the call deleted, main proves it.

## Model

A threaded destruction is now a read-modify-write of the barrier's SC
state, which counts arrivals. POSIX leaves destruction undefined while a
thread is blocked on the barrier. Arrivals take consecutive tickets, so no
thread is blocked exactly when the count read is a multiple of the
barrier count. The admission query must prove that on every path that
reaches the destruction. The destruction then writes the uninitialized
marker. A later wait or destruction reads that marker and fails
admission, and a later initialization fails the existing check that
initialization comes before every other use. Threads whose group is
complete may still return from their wait after the destruction, as
glibc allows. The sequential model still returns 0.

TSan reports a race between the destruction and the worker leaving
`pthread_barrier_wait` in the new safe test. Its interceptor treats
destruction as a write to the barrier, while glibc's destruction waits
for the threads to leave. It reports no race on the data the barrier
orders. Under ASan and UBSan, the safe test exits 0 and the failing test
reaches the error on every run.

## Result

| Task | Expected | Main | This change |
| --- | --- | --- | --- |
| phase-sum | true | UNKNOWN | true, 0.1 s |

No other verdict changed. Seven tasks ran close to 60 seconds on a busy
machine. I ran them again with the two binaries in turn. The two
binaries gave the same verdicts, and each was sometimes the faster one.

## Remaining refusals

These are the 46 tasks that this change still leaves UNKNOWN at 60
seconds, grouped by the reason the thread encoding gives.

| Group | Tasks | Count |
| --- | --- | ---: |
| Automatic storage shared with workers (#2075) | 28-race_reach_45-escape_racing, race-2_3-container_of | 2 |
| Same mechanism as #2075: a stack record with a mutex, or a local, reached by workers | race-2_2, race-2_4, race-2_5 and race-3_2-container_of(-global), 28-race_reach_46-escape_racefree | 5 |
| Thread-specific data (`pthread_key_*`); the key also escapes through pthread_create | tls_basic, tls_destructor_worker | 2 |
| Read-write locks | 18_read_write_lock | 1 |
| Recursive mutex attributes | overdraft | 1 |
| Thread result points into storage outside the private domain | lookup-wrong-key | 1 |
| Time limit (false found at about 110 s) | stack-2 | 1 |

Follow-up issues: none
