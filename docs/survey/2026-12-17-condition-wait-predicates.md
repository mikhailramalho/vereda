# Recheck the waited predicate after reacquiring the mutex

The existing reduction kept a single header test after a representative
condition wait. A short-circuit condition can have several blocks and several
exits. Dropping the remaining blocks would lose both checks and exits.

The invariant on a failed test is unchanged loop-carried registers and
restored mutex ownership. The shared values may change. For a loop with a
read-only predicate and one wait on its unique back edge, the scheduler can
run the intervening environment steps during one release when the other
threads cannot observe intermediate reacquisitions. The waiter can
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

## Observable reacquisitions

Review found that the original reduction could prove a false assertion
safe. A waiter tests a predicate that never becomes true. A second thread
probes the mutex four times and signals on each successful acquisition.
The sequence busy, free, busy, free requires a second release. Dropping
that release removed a real counterexample.

The walker now checks uses of pthread_mutex_trylock and pthread_mutex_timedlock
throughout the module, independently of thread traversal order. A direct
probe on a different defined global is disjoint. Address-taken probes and
unresolved mutex arguments conservatively count as observers. This guard
also applies to plain waits, helpers and unlock/lock polling. It does not
add a model of timed mutex acquisition.

When a probe can observe the mutex, the walker keeps the full transition
after the recheck, including release and reacquisition. It checks program
failures first and reports UNKNOWN if a further iteration is reachable.
An explicit larger unwind can expose later failures. The same conservative
refusal can affect a probe in an unreachable helper or an unresolved
pointer that actually names another mutex.

Four examples covering short-circuit waits, timed helper waits, plain
waits and unlock/lock polling previously gave TRUE in all 24 combinations
of pointer width and default, k-induction and nonincremental modes. All
24 now reach the error in main. The short-circuit and helper regression
pairs use native rendezvous to force the four observations. ASan and UBSan
runs at both widths exit with 42 for the false twins and zero for their
safe counterparts. Vereda conservatively reports UNKNOWN for the safe
probe twins. A direct probe of a distinct mutex preserves both verdicts
in the original short-circuit pair.

Follow-up issues: #2124
