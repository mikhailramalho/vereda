# Condition variables reached through shared pointers

The remaining storage rejection in the pthread-divine case from #2117
came from a condition field in one of two barriers. A worker loads the
barrier pointer from an argument record. The SC read source is unknown
when the walker sees the condition operation.

For a symbolic condition pointer, issue a guarded operation on each
registered condition field. Check that every enabled call selects a
registered field once the SC read sources are constrained. The lifetime
and initialization checks use the selected guard. The wait keeps one
ticket through release and reacquisition, even when several fields are
possible. The dynamic mutex binding and destroy checks compare actual
condition pointers under the wait guards. Threaded pthread_cond_destroy
now uses the same model as the single-thread synchronization path.

The merge with main keeps its TLS capture audit. Runtime arguments are
initialized before recording the initial memory state, and only threaded
walks enable forwarding.

## Checks

The new tests select one of two condition fields in a shared stack record,
exercise a timed wait and broadcast, and distinguish the two assertions at
both pointer widths. A possible uninitialized or destroyed target gives
UNKNOWN at both widths. The SC, thread, pthread, single-mutex, data-race and
imported Unix selection executed 855 tests successfully and skipped 586.
The native SC aggregate was excluded from that selection.

## Issue sample

I used the 12 inputs in #2117 with ILP32, incremental BMC, k-induction and
a 60 second limit per input. The property selection follows the earlier
prefix survey except for clhlock and one_time_barrier_twice_2t, where the
current task metadata specifies valid-memsafety and no-data-race respectively.
Threaded runs use bounded SC exploration. The first pass used up to five
concurrent verifier processes.

Before adding the condition split, idxunknown_lock and funloop_simple
reported data races. Funloop_hard2 passed memory safety. Arraylist_nr-deref
reported a dereference failure and arraycollapse_rc reported a memory
tracking failure. These agree with the task metadata. Both libvsync cases
entered SC exploration and timed out. All three 10,000-worker cases timed
out at bound seven. Reducing their worker counts would need a proof that
the omitted workers cannot affect observed intermediate states.

On isolated reruns with the condition split, arraycollapse_nr reached the
solver at bound seven and timed out. The barrier program advanced from
UNKNOWN on unresolved synchronization storage to the expected FALSE_DATARACE
in 39.94 seconds. The new assertion pair ran under ASan and UBSan at both
widths with exit codes 0 and 42.

Follow-up issues: #2117
