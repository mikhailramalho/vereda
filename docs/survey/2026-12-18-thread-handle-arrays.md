# Thread handle array refusal survey

Surveyed main 46e55942b (including #2206), using each YAML's ILP32 model, incremental BMC and k-induction, with a 120-second limit and an 8 GiB address-space cap. Thread detection selects bounded SC exploration without induction.

| Task | Property | Before (bf180b608) | Current main / after survey |
| --- | --- | --- | --- |
| pthread/reorder_2-2 | valid-memsafety | UNKNOWN: invalid pthread handle storage | Same |
| pthread/reorder_5-2 | valid-memsafety | UNKNOWN: invalid pthread handle storage | Same |
| pthread/twostage_3-2 | valid-memsafety | UNKNOWN: invalid pthread handle storage | Same |
| goblint-regression/04-mutex_20-stdfun_rc | no-data-race | UNKNOWN: unmodelled threaded call __isoc99_scanf | Same |
| pthread-protocols/monitor-semaphore | no-data-race | UNKNOWN: invalid synchronization signature | Same |

## Handle storage diagnosis

Temporary instrumentation distinguished alignment, create-storage readability, and global initializer obligations. All three handle refusals occur in the deferred `mem.readable(st, handle, bytes)` obligation in `threadCall`, not `auditCell`'s zero initializer proof. Two create readability obligations were collected in each run; the last one failed admission after SC constraints. Alignment did not require a deferred obligation.

These sources accept positive thread counts parsed from command-line strings with `sscanf`, then allocate variable-length arrays of `pthread_t`. The counts are not bounded above. In ILP32 each handle occupies four bytes. `memoryAccess` checks allocation extent against `PTRDIFF_MAX` before multiplication; without the separate VLA size property an oversized allocation becomes an empty object. Thus positive counts above 536870911 do not provide a live four-byte handle cell even at index zero. A solver obligation requiring every create to write a live cell cannot be proved for these programs. Accepting that obligation would discard real invalid-storage paths. This is a bounds issue rather than the proposed missing support for valid loop-indexed cells. Per the task's exception for a different cause, no handle mechanism or regression tests were added.

As diagnostic controls only, copies of both reorder programs disabled command-line parsing and retained their built-in default counts. Both verified TRUE (complete unwinding at bound 3 for reorder_2). These controls are different programs, not answers for the original YAML pairs. The default-count twostage control initially timed out at 120 seconds under concurrent test load; its isolated retry verified TRUE at bound 3 in 76.910 seconds (75 checks passed). Temporary instrumentation was removed; production sources are unchanged.

## Other refusals

The scanf task calls `scanf("%9d", &myglobal)` while a worker increments `myglobal`. The threaded declaration admission rejects `__isoc99_scanf`: the existing integer scanf summary requires private destinations, whereas this destination is shared. A fix needs guarded SC write events for assigned conversions, preserving failed conversions, assignment counts, representability and partial assignment behavior, so the input write can participate in race detection. Simply allowing the sequential memory summary would miss the race.

The monitor task implements a binary semaphore using a mutex and condition variable, rather than POSIX `sem_t`. Temporary diagnostic instrumentation identified the rejected call as the user-defined `void sem_wait_permit(void)`. Threaded dispatch sends every name beginning with `sem_` to `otherSyncCall`, including defined application functions. The common signature gate then rejects this zero-argument, void-returning helper before its body executes. A fix needs dispatch restricted to recognized POSIX semaphore APIs (with their individual signatures), while ordinary defined helpers execute their bodies. Subsequent condition-variable exploration and the 5000-round loops would still need validation. No synchronization modeling changes were made.

## Validation

All 914 Vereda tests matching thread, pthread, race or sc_ pass.

## Follow-on: preserve application bodies in threaded library dispatch

Library recognition now shares `ir::hasLibrarySemantics`: declarations and bodies tagged `vereda.linked.model` qualify; ordinary definitions do not. The walker gates threaded library dispatch, library exclusions, mutex-only synchronization and sequential-prefix library refusals with that predicate. This includes `sem_`, `pthread_`, `__vereda_sync_`, and exact-name library handlers such as process exit. Declarations and linked models retain their existing dispatch. Program-defined `sem_wait_permit` and `sem_post` helpers execute their bodies.

IR preparation uses the same predicate when checking `pthread_create`, attaching synchronization storage annotations, rejecting unsupported `pthread_` calls, and excluding `realloc`, `alloca` and `__VERIFIER_nondet_memory`. Without this earlier check, an unsupported marker could reject an application helper before the walker reached its body. Prefix-forwarding spawn detection also checks the predicate.

SV-COMP's reserved `__VERIFIER_atomic_*` names have separate semantics: program-defined functions with that prefix execute atomically. The committed IR block that inserts begin/end markers and clears memory effects is retained exactly, as is the treatment of begin/end definitions as bodyless markers. Atomic-region accounting is unchanged. The six `sc_sync_atomic_function`, `sc_sync_atomic_stubs`, and `sc_sync_atomic_worker` safe/false fixtures are identical to HEAD. An initial implementation incorrectly changed these semantics; that change and its fixture edits were reverted before final validation.

Four new sources (`thread_user_sem_name` and `thread_user_pthread_name`, each with a `_false` twin) run both ILP32 and LP64. They exercise application-defined `sem_post`, `sem_wait_permit`, `pthread_cond_signal`, and a `pthread_` helper. Safe twins use a real mutex; false twins expose the race. These fixtures contain no reserved atomic marker definitions or calls. The provided original comparison binary gives TRUE for the safe sem twin and UNKNOWN for the other three, in both widths.

The LP64 programs run cleanly under native ASan+UBSan; the ILP32 ones were not run natively.

This change passes all eight new width cases: both safe twins give TRUE and both racing twins give FALSE_DATARACE.

Follow-up issues: none
