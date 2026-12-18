# Reusing a released block in a threaded walk

In #2188 the walk builds main before the workers. A successful allocation
after a join can take a block freed in the worker even though main has
already been walked. The sequential vacancy summary cannot answer this
question during construction.

Give each allocation a layout choice when the thread model and numeric
address observations are both active. Resolve it after linking SC reads.
At a shared start, each earlier successful allocation must have a valid
free strictly before the new allocation. A valid free itself follows the
allocation, so equal clocks cannot share a start. The earliest occupant
reserves a fresh block. Later occupants may skip fresh placement only
when an earlier block provides sufficient capacity. A smaller occupant
does not consume the remaining capacity forever.

Object identities stay separate. A conversion back from an integer
selects the newest matching allocation before the conversion in schedule
order. It keeps the older match outside a smaller replacement's extent.
A direct pointer retains its original identity for lifetime checks.

## Checks

The ILP32 and LP64 tests cover reuse after joining the releasing thread,
reusing the original capacity after a smaller allocation, address
decoding, a later free, and live or oversized occupants.

All six pthread-race-challenges/per-thread-array-join-counter inputs
with no-data-race, ILP32, incremental BMC and k-induction hit the heap
reuse refusal at bound one on 5a7b0c6cb. Removing just the final
free(tids) from temporary copies on that revision exposes the separate
shared-storage or synchronization admission failure on all six.

With the fix on 020711c2c all six unmodified inputs reach that same
admission check and remain UNKNOWN at bound one, both with a one-step
limit and the default maximum. The change removes the allocation refusal
in #2188. The remaining verdicts fall under the broader #2121.
