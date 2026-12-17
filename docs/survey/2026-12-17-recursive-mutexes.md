# Recursive mutexes under sequential consistency

The four recursive mutex tasks in the #2122 sample stopped at
`pthread_mutexattr_init`. Each uses a mutex initialized before two workers
start. The workers lock it again inside a helper.

The SC ledger tracks attributes from initialization through destruction.
A mutex reads its type once at initialization. Changing or destroying the
attribute object later leaves that mutex unchanged. Programs that set a
type store the kind, 32-bit depth and owner together in one mutex state.
Every recursive acquisition increments the depth and only the final unlock
clears the owner. A condition wait performs one unlock and one lock, so
a nested owner retains the mutex across the wait. The loop shortcut that
assumes an unlock releases the mutex cannot apply in this case. Programs
without a type setter keep the owner-only encoding.

ERRORCHECK reports EDEADLK on a blocking self-lock and EBUSY on a busy
trylock. Both typed kinds report EPERM for non-owner unlock. A condition
wait that would ignore this error fails admission.

## Validation

All four ILP32 results match the task metadata under a 60-second limit.

| Task | Result | Failing operation |
| --- | --- | --- |
| log-then-race | FALSE_DATARACE | Counter update after release |
| interest-overflow | FALSE_OVERFLOW | Signed addition |
| overdraft | FALSE_REACH | Balance assertion |
| history-overflow | FALSE_DEREF | Second history write |

The recursive and ERRORCHECK regression pairs each ran at 32 and 64 bits.
The recursive pair probes the mutex from another thread before and after
the final unlock, including a timed wait at depth three. The ERRORCHECK
pair tests non-owner unlock and both forms of self-lock. Native runs with
ASan and UBSan exited 0 for the safe cases and 42 at the deliberate error
for the false cases, without sanitizer diagnostics.

Follow-up issues: none
