# Reusing a released block in a threaded walk

In #2188 the walk builds main before the workers. A successful allocation
after a join can take a block freed in the worker even though main has
already been walked. The sequential vacancy summary cannot answer this
question during construction.

Give each allocation a layout choice when the thread model and numeric
address observations are both active. Resolve it after linking SC reads.
At a shared start, the earliest occupant reserves a fresh block.
Each overlapping earlier successful allocation must have a valid free
strictly before the new allocation. A valid free itself follows the
allocation, so equal clocks cannot share a start.

The original request is no upper bound on the size available at that
address. An allocator may round both requests into the same size class.
In #2198 the 16-byte and 24-byte requests demonstrate this. Keep a
sequential vacancy map of freed starts and check the actual ranges of
live objects, including their one-past addresses. Require the new extent
to fit without wrapping. Check deferred stack placements too, whichever
of the two objects receives its address first.

Object identities stay separate. A conversion back from an integer
selects the newest matching allocation before the conversion in schedule
order. It keeps the older match outside a smaller replacement's extent.
A direct pointer retains its original identity for lifetime checks.

## Checks

The ILP32 and LP64 tests cover reuse after joining the releasing thread,
successive reuse, address decoding, a later free, and live neighbors.
The previous PR revision df6083a7e gave TRUE on the sequential and
threaded 16-to-24-byte examples at both widths. The revised model returns
FALSE_REACH on all four runs. A memory test places a
neighbor 32 bytes above the freed start and requests 64 bytes. Growth
across that neighbor is feasible only if it has been freed. While the
larger block lives, the neighbor's start remains unavailable.

All six pthread-race-challenges/per-thread-array-join-counter inputs
with no-data-race, ILP32, incremental BMC and k-induction hit the heap
reuse refusal at bound one on 5a7b0c6cb. Removing just the final
free(tids) from temporary copies on that revision exposes the separate
shared-storage or synchronization admission failure on all six.

With the fix on 020711c2c all six unmodified inputs reach that same
admission check and remain UNKNOWN at bound one, both with a one-step
limit and the default maximum. A diagnostic build identified the first
failing obligation in the reverse scan of `heapInvalid` in
`Walk::finishThreads`. All six reject
the cleaner thread's four-byte load of `threads_total` in the shared
access admission check over `threadMemoryAdmission`. The zero-based
access index is 34 for -race, 36 for -2 and -race-4, and 35 otherwise.
The verifier stops before reporting a data-race verdict.

Follow-up issues: none
