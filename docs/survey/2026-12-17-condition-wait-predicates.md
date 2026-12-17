# Recheck the waited predicate after reacquiring the mutex

The existing reduction kept a single header test after a representative
condition wait. A short-circuit condition can have several blocks and several
exits. Dropping the remaining blocks would lose both checks and exits.

The invariant on a failed test is unchanged loop-carried registers and
restored mutex ownership. The shared values may change. For a loop with a
read-only predicate and one wait on its unique back edge, the scheduler can
run the intervening environment steps during one release. The waiter can
remain blocked or wake spuriously, reacquire the mutex and evaluate the whole
predicate with fresh reads. Only actual exits continue, including exits on
the initial test. This assumes neither fairness nor a bound on wakeups.

The same reasoning covers a helper whose only effects are the wait, private
deadline construction and checks on invariant inputs or the wait result.
The ordinary wait model checks deadline validity, synchronization identity,
release and reacquisition. Changing carried variables, observable writes
and unrecognized calls retain coverage obligations. Only the innermost
cycle containing the wait gets the special spurious-wakeup refusal. An
enclosing loop still needs its own coverage proof.

## Measurements

A scan of 65 SV-Benchmarks property runs with condition waits in the pthread
and Goblint suites found ten instances of the explicit refusal on main.
The comparison used the declared data model and a 60-second limit per run.

| Task | Property | After |
| --- | --- | --- |
| cond-gate-early-close | no-data-race | FALSE |
| cond-gate, cond-countdown-latch, cond-readers-writer-two-cvs | no-data-race | timeout |
| handover-job-queue, monitor-reserve-commit, monitor-rotation, rw-monitor | no-data-race | timeout |
| 43_NetBSD_sysmon_power_sliced-pthread | unreach-call and no-data-race | timeout |

The race in cond-gate-early-close is between the worker reading a setting
at line 30 and the controller updating it at line 48. The other nine runs
cost more time without reaching a verdict as the enclosing loops deepened.
No timeout counts as a proof.

The short-circuit and timed-helper regression pairs force the publisher
to acquire the same mutex after the waiter releases it. With ASan and UBSan
at both pointer widths the safe programs exit normally and the failing
programs reach the error hook with exit code 42. The verifier agrees.

Follow-up issues: #2124
