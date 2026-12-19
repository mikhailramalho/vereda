# Sequential barriers and attribute calls

On a391fe3cf the process-shared wait in #2209 stopped at an opaque call.
The single-thread barrier blocking marker prevented an early termination
proof as intended, but it also enabled the mutex ledger. With that ledger
active, even mmap can stop the walk before the attribute calls.

The walker and the driver's schedule coverage check now use the same
predicate for mutex operations. The termination proof still checks for
both mutex operations and the blocking marker. Switching only the walker
left two safe barrier benchmarks UNKNOWN because the driver demanded
schedule coverage from a sequential walk.

Sequential POSIX barrier and condition attribute calls retain the ordinary
opaque return and argument memory effects. Their explicit arguments cover
their possible writes, including getter results. A matching name and C
signature are required. The existing mutex attribute model continues to
track the type copied at mutex initialization. The change leaves fork and
mmap opaque and does not model interprocess scheduling.

All 31 pthread-barrier tasks matched their expected verdicts on LP64 with
k-induction and each task's property file. The only change from a391fe3cf
was unreach-reachable-process-shared-wait, from UNKNOWN to FALSE_REACH.
The reduced process-shared case also reached the error natively with
address and undefined behavior sanitizers.

Follow-up issues: none
