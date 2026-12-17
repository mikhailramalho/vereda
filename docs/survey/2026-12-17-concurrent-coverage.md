# When a finite SC result proves safety

At 370e64dba the empty worker and join in
`sc_coverage_property_unknown.c` gave TRUE for no-overflow. No sanitizer
checks remained, so the driver wrote a correctness witness before the
walker could reject the unsupported property. Threaded modules now skip
both this shortcut and the sequential termination proof. The driver and
walker use the same test for a used `pthread_create`.

The eager SC encoder reports complete schedule coverage because it orders
the ledger without a round or context limit. Rank compression leaves room
for a distinct positive clock for every event, including disabled events.
The walk publishes this result only after its storage and synchronization
checks finish. A fresh BMC state starts without that evidence. An
unsupported walk still permits a separate search for bugs before spawn,
which cannot establish safety.

The driver also requires a passing solver status for every admission and
unwinding check. This includes worker loops, recursion and recursive
creation, even when the user disables ordinary unwinding assertions.
Incremental BMC can still extend a reachable cut. A real violation still
takes priority. The recursive spawn regression exercises an explicit
bound and an exhausted incremental search with multiple properties.

Follow-up issues: #1557 for sequential optimizations under interference,
#48 for additional concurrent checks and #1561 for progress properties.
