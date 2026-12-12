# Nullable link closures and termination (#1080, part of #376)

The starting tree already follows invariant pointer loads for induction. Its
worklist follows every concrete pointer, including null, and refuses a read
outside a known object. The last link of the twenty-node example therefore
defeats closure. A second obstacle is independent of null. The scalar rank
prover accepts total integer code, and the termination walk previously used
an arbitrary remaining iteration only with a symbolic SCEV bound. A finite
set of states can still contain a cycle.

## Closing the pointer domain

Recognize a header equality or inequality with null whose null successor
leaves the loop. Every contributing link load must be inside the loop and
outside the header. The branch therefore guards all those reads. Retain
null as a complete header pointer and stop expanding just that node. The
exit and the checks on its path still run. An unguarded load from null, an
unknown displacement or an out-of-bounds slot cannot use this rule.

Use complete object and offset pairs throughout. Fixed incoming pointers
seed the worklist. For the new termination proof include the actual
arrivals at the unwind cut too. Each slot read adds all concrete arms of
its result. Each subsequent header is covered by induction because every
accepted incoming operation preserves a covered value or loads one of
these slots. The worklist terminates on repeated values, without a depth
limit. Losing branch correlations can introduce extra edges.

An inventory of objects allocated so far would miss later allocations.
Instead require the existing lifetime, write-set and post-havoc checks
for link stability. For the new cases check the first byte's stored
provenance against the loaded object as well. The memory layer can decode
integer bytes afresh when a later allocation covers their address.
Provenance stored with a pointer fixes its object. Zero decoded as null
stays null because no allocation covers address zero. A store of a fresh
allocation into a link invalidates the closure.

## Proving progress

At a termination cut without the usual SCEV proof, require a loop without
subloops and a guarded phi whose every back edge supplies one of the
analyzed loads directly. Record all edges, even those to previously seen
values, including both arms of pointer choices. Remove vertices of
indegree zero until none remain. If all vertices disappear, the maximum
remaining path length is a natural number that decreases on every back
edge. Shared suffixes are harmless. A cycle, a reset to a seed or an
unchanged incoming pointer prevents this proof.

This justification is local to the current memory snapshot. The walker
still executes an arbitrary remaining iteration and continues down its
exits. It can therefore check calls and subsequent loops. Failure leaves
the ordinary unwind obligation in place.

## Verification

At both widths the twenty-node array and a branching list with a shared
suffix changed from UNKNOWN to TRUE. The original cycle, the cycle with
a scoped local, a choice with a cyclic arm, and a reset on an acyclic
list stayed UNKNOWN. The four-object reachability test changed from
UNKNOWN to SUCCESSFUL by induction at bound one. Its twin still reached
the error on the second iteration. These sixteen comparisons against
d7e67cdc8 lost no answers.

The transition unit checks that null exits, both concrete steps are
possible, and no other continuing step exists. A store of a new local's
address into a link must prevent the transition. Sanitized C executions
agreed with the sample, using native 64-bit execution and 32-bit emulation
because native 32-bit execution was blocked.

Follow-up issues: Handle mutable links and later allocations through an inductive heap invariant, and prove progress for guarded updates beyond direct loads.
