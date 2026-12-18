# Remaining heap synchronization tasks after #2175 and #2178

Part of #2121. Mutexes and condition variables in heap memory and struct
fields are admitted since #2128, #2140 and #2175, and #2178 admits joins
through handles stored in heap tables and lists. This entry records where the
two remaining task families stop. All runs use the task's property file,
ILP32, `--incremental-bmc --k-induction` and 60 seconds.

## Counter tasks

All six `pthread-race-challenges/per-thread-array-join-counter` variants
(base, -2, -race, -race-2, -race-3, -race-4) stopped before #2178 at bound 1
with `pthread_join handle lacks create provenance`. With #2178 they all stop
at `threaded heap address reuse` in `Walk::finishThreads`: the walk refuses
freed-address reuse once a threaded program frees memory and has more than one
heap allocation. That is allocation semantics, not pthread storage, and is
tracked as #2188.

## Work-stealing queues

`pthread-complex/workstealqueue_mutex-1` (no-data-race) and `-2` (all four
properties) time out before and after these changes. With the step of 2 that
the property files select, the walk visits bound 1, then bound 3, where it
times out. At bound 3 the SC encoding has 1,536 events and 41,942 eligible
read-from write choices. The mutex addresses are concrete, so mutex identity
candidates add no branches.

A profile of the bound-3 walk puts 81% of samples under the solver's
`check_sat`, 80% under `Walk::finishThreads` and 64% under its
`rejectInvalid` lambda, which checks the admission obligations one query at a
time after `concurrency::sequentiallyConsistent` and race checking. CaDiCaL
propagation is 28% of self time. The cost is in admission solving over the
read-from encoding, so cheaper read-from constraints (#2079) are the lever;
no smaller general change was found.

Follow-up issues: #2188
