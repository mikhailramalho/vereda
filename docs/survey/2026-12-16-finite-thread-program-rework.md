# Finite thread-program review rework

The review exposed admission gaps rather than an incorrect SC verdict. A
bounded creation loop with handles in an array was rejected at its alloca, then
at the frontend's uninitialized-memory marker, and at the whole-object handle
restriction. Integer loop arguments and computed worker results were rejected
by the blanket pointer/integer conversion exclusion. These restrictions also
excluded ordinary fixed global array cells.

## Address and handle admission

Static private arrays of scalar elements now use the existing private memory
model. A create writes one resolved, pointer-sized aligned handle cell wholly
inside its allocation. The handle audit still follows SSA copies, helper
parameters and returns, and checks every definition. Disjoint stores to other
cells do not count as partial overwrites; overlapping, unresolved or partial
stores still refuse. Nonzero numeric initialization of a shared handle cell
still refuses, including at a nonzero array offset. Initialization obligations
remain separate from the successful continuation guard. The frontend's
uninitialized-memory marker is admitted as its existing no-op; it does not
initialize the array.

Shared accesses must resolve to a constant object and offset. Walking the
fixed array type checks that the access exactly names a declared scalar leaf,
within its array bounds. Communication uses the complete cell address as its
identity, with its initial value read from the initial memory state. Thus writes
to different elements cannot become sources for each other. Symbolic shared
indices, overlapping type-punned accesses, shared pointer cells, heap sharing,
and accesses to another thread's private storage remain outside this class.

## Computed arguments and results

Pointer/integer casts use the ordinary memory address conversion, which
preserves the computed bit value and its address provenance. Worker arguments
and integer observations carry coverage obligations excluding private storage.
They can carry integers computed by loops, branches, nondeterministic choices,
or recursion, or resolved global pointers. This is not a special case for a
particular recursive function or constant argument. Joins continue to constrain
their result to the selected worker's guarded return or pthread_exit result.
The existing result admission prevents escaping private storage, and a computed
integer is never used as an invented pthread handle identity.

## Incremental depth and clocks

Threaded walks rebuild the complete ledger at each visited depth. For cuts
without a known sufficient finite depth, the driver now uses the existing
doubling progression, including its final configured bound. Skipping an
intermediate depth changes search order only: a later prefix includes earlier
violations, and every visited depth retains all loop, recursion and lifecycle
coverage obligations. Explicit bounds and disabled unwinding assertions retain
the same mandatory coverage rule.

SC program order strictly orders every event in a thread, including local
events. Adding pairwise clock distinctness for same-thread communicating events
is therefore redundant. The SC consumer now emits that extra constraint only
for different threads. All read-source and no-intervening-write constraints
remain. The unbounded nondeterministic worker reaches the existing default cap
of 384 and returns UNKNOWN; with --unwind 5 it also returns UNKNOWN. No runtime
threshold or time-dependent switch is used.

## Validation

New safe/false pairs cover handle arrays with pointer-carried loop indices,
recursive computed results, and nondeterministic recursive results. A missing
third join has its own false regression. Admission fixtures cover numeric and
partial corruption of a nonzero handle cell, and insufficient array-loop bounds
with and without unwinding assertions. An unbounded worker retains UNKNOWN at
its cap, while its false twin still yields a finite counterexample. Default and
--unwind 5 runs exercise the reported finite examples.

Every added C fixture is compiled and run with address and undefined-behavior
sanitizers. The safe cases terminate cleanly and each false case reaches the
native error exit. The missing-join replay blocks the third worker before its
write while main checks, using a mutex to avoid native data races. Admission
fixtures exercise valid native POSIX joins, and the unbounded worker's native
nondeterministic replay chooses a finite execution.

The existing fixed-array exclusion regression now proves TRUE. The imported
array_loop_summary_threads pair improves from UNKNOWN to TRUE/FALSE; only its
mode and recorded-verdict metadata change. Native sanitizer replays confirm
the joined values and the counterexample that observes a half-written array.
The 60-task pthread sample gives the same paired verdicts as main: 58 UNKNOWN,
one correct FALSE, one compile error, no TRUE, no timeout, and no wrong answer.
The final SC selection passes all 102 registered executions, including native
sanitizer replay of all 94 SC C fixtures. The concurrency test selection
passes its 597 entries before the last seven explicit-bound executions were
registered; those seven also pass in the final SC selection. Both prescribed
owned-suite halves pass, and their union with the final SC selection covers
all 7,034 final owned names: 6,773 passed, 261 expected skips, no missing cases,
and no failures. Existing imported runner ERROR records remain 211, and the
only changed existing imported verdicts are the two array cases above.
Skipped and error results are not proofs. Exported witnesses were not
independently validated.

Follow-up issues: none
