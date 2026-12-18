# Dynamically selected pthread key destructors

The key implementation in #2132 handled the four reported examples in
#2118 with direct callbacks. A destructor loaded through shared memory
can depend on a schedule the solver chooses after all workers are walked.

Capture the function pointer when the key is created. Associate each
compatible address-taken definition with its equality guard. A null
pointer needs no callback, and a possible unmatched target on successful
creation keeps the result UNKNOWN. The alternatives share one position
in each cleanup permutation. Clear the association under the invocation
guard before entering the selected callback.

A destructor can create another key without a callback. Keep generation
indices across calls and copy the current dispatch list before invoking
a destructor so growing the table cannot invalidate the traversal.
Registering new destructors during cleanup would change the set being
permuted and remains unsupported. Recursive thread exit and key uses
whose creators have yet to be walked retain their existing limits.

All 156 selected pthread, thread, TLS and race regressions passed. The
new cases include 32-bit and 64-bit loads from a mutable callback slot,
a failing assertion reached at pthread_exit, an unresolved target, and
table growth during cleanup. All eight ILP32 property checks in
pthread-divine/tls_basic and tls_destructor_worker matched their expected
verdicts with k-induction selected. Only the worker destructor reachability
case reported FALSE_REACH.

Follow-up issues: #2118
