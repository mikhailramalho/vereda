# Read-only condition waits through record fields

A wait in a helper often reads a predicate and recomputes the addresses of
a condition and a lock from the same record argument. At a spurious wakeup
the argument still has the same value. Constant GEP indices preserve this
identity even if the instructions execute in the loop.

Extend the predicate invariant from #2124 to integer reads at fixed offsets
from globals, static stack slots and function arguments. A direct condition
wait can use these addresses for its lock and condition too. As before,
the walker checks the initial test, a release and reacquisition, and the
complete predicate with fresh loads. A changing pointer, an effectful body
or a changing loop-carried value prevents this reduction. The ordinary
access and synchronization checks still apply. If another thread could
probe the mutex, retain the obligation for repeated reacquisitions. A
formal argument alone cannot establish disjointness from a global probe.

## Checks

The new record test holds the lock before spawning the publisher, so a
successful assertion requires at least one release. Main gives UNKNOWN
for both reachability and data races at 32 and 64 bits. With the invariant
both properties prove safe. Changing the expected value finds the same
assertion failure as main. Adding a write after unlocking finds the same
race with the waiter. The native safe and false assertion twins under
UBSan exited with 0 and 42 respectively.

A probe through a record field retains UNKNOWN at both pointer widths.
A local control adding a shared write to the wait body still produced
the unbounded condition-wait refusal.

## Original benchmarks

On the ILP32 no-data-race runs for pthread-divine barrier_3t,
one_time_barrier_3t and one_time_barrier_twice_3t, the wrapper with
incremental BMC and k-induction advances from the bound-one wait refusal
to bound three. All three exceeded the 80-second measurement limit. In a
diagnostic run they reached the SC admission checks after event
construction. No new verdict is claimed for these three.

Follow-up issues: none
