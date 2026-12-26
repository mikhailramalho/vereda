# Forward analysis on the shared prepared module

Entry signs use the module-wide private scalar cell audit from #2772.
They keep the ranking-specific check for loads before a defining store
and seed global ranges only from an exact initializer field. Intervals
and octagons still use the narrower whole-cell predicate. A private field
is not automatically a valid whole-cell input for those domains.

Affine candidates, scalar reachability frames, table format proofs and
header fact export borrow dominance and loop information from the driver
on the prepared module. Standalone calls get a local cache. A ranking
proof over a transformed module continues to use its own analyses.
No domain result, context or widening policy is shared.

The finite-region queue can also serve domains that need to distinguish
the first visit from a join producing bottom or reject a conflicting
incoming edge. The native scheduling test verifies that a failed visit
stops the proof even when a self edge has queued another visit.

Follow-up issues: none.
