# Bounded setup loops before the first worker

In #2117, libvsync/clhlock initializes three nodes before starting three
workers. Waiting for the initialization loop to fit the global bound also
deepens each worker loop and its nested spin waits. The first worker
already dereferences a null queue-node pointer. On 05416263e an explicit
bound of four reached the worker loops but timed out after 35 seconds.
Giving just the initialization loop four visits at bound one exposed
FALSE_DEREF in 0.565 seconds.

During incremental thread exploration, allow the existing small constant
trip-count rule to extend loops before the first worker. These iterations
still produce fresh event clocks, guards and memory checks, so the
sequential rule requiring no new symbols cannot apply. Each extra visit
uses the shared folding budget. Keep the existing count limit, explicit
loop bounds and cut checks, and test for publication again on every back
edge. No worker or intermediate memory effect is removed. The normal
incremental run now reports FALSE_DEREF at bound one in 0.266 seconds
when run alone.

## Issue sample

I ran the ILP32 inputs with --k-induction, incremental BMC and a 60 second
limit each, using a release build on 05416263e plus this change. Some runs
overlapped other tests. This branch does not include the open changes in
#2144 or #2182.

| Input | Property | Outcome |
| --- | --- | --- |
| 05-lval_ls_13-idxunknown_lock | no-data-race | FALSE_DATARACE |
| 06-symbeq_03-funloop_simple | no-data-race | FALSE_DATARACE |
| 06-symbeq_05-funloop_hard2 | valid-memsafety | TRUE |
| 09-regions_11-arraylist_nr-deref | valid-memsafety | FALSE_DEREF |
| 09-regions_12-arraycollapse_rc | valid-memsafety | timeout walking bound 1 |
| 09-regions_13-arraycollapse_nr | valid-memsafety | timeout walking bound 1 |
| 28-race_reach_70-funloop_racefree | unreach-call | timeout at bound 7 |
| 28-race_reach_72-funloop_hard_racing | unreach-call | timeout at bound 7 |
| 28-race_reach_76-tricky_address3_racefree | unreach-call | timeout at bound 7 |
| bounded_spsc | no-data-race | timeout walking bound 3 |
| clhlock | valid-memsafety | FALSE_DEREF |
| one_time_barrier_twice_2t | no-data-race | UNKNOWN on synchronization storage |

The two arraycollapse cases build symbolic heap lists before publication,
the target of #2144. The three race-reach programs create 10,000 workers.
Their create loops stop qualifying as soon as a worker exists. Removing
workers would require proving that the omitted interleavings preserve
intermediate observations. The producer and consumer in bounded_spsc
still have nested polling loops after publication. The barrier selects
condition fields through a shared pointer, covered by #2182.

Remaining work is tracked in #2117.
