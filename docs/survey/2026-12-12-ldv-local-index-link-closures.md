# Local index bounds and finite pointer-link closures

Issue #1594 revisits the kbic and vmw_balloon observations in the
[LDV step-locals survey](2026-12-11-ldv-step-locals.md). The baseline is
`aeed9379d`, the locally available origin/main including the
[foreign write changes](2026-12-12-foreign-write-shapes.md). Both measurements
use the 32_1 Linux 3.4 YAMLs' preprocessed inputs, LP64, unreach-call,
incremental BMC and k-induction with a 120-second KILL deadline.

## Kbic

In `kbic_log_adapter` the six constant stores initialize the elements of
`mode_string`. The lookup uses a separate signed int loaded from byte 12
of the adapter. There is no comparison between this load and the lookup.
The two logging wrappers pass the supplied adapter straight through. The
LDV main passes each wrapper a local pointer with no assignment establishing
a range for the field.
The extension to pointer width and multiplication by eight leave both
negative indices and indices greater than five possible from the type alone.
A check on a prior load would also need a proof that intervening effects,
including calls through aliases, preserve its value.

The bounds check in `Walk::accessChecks` is gated by `accessChecked()`.
For unreach-call this gate is closed. Even when enabled, an UNSAT bounds
violation through base bound k establishes the range only on those paths.
For example, a mode that increases once per iteration can satisfy the range
through the first six accesses and then violate it. Assuming the range at
the arbitrary header would remove precisely the transition that must be checked.

A range proved at every reachable access could justify the admission. A
checked candidate would need initiation and preservation, with the exact
callee load tied to that invariant on every path reaching the access.
Today's candidates refer to header phis, scalar globals and available
invariant integers. This load of an adapter field in a callee is none of
those. The static privacy audit also precedes the arbitrary-state walk.
There is no independent proof available to that audit. Kbic therefore
keeps its first refusal at `kbic_log_adapter: mode_string`.

## Vmw_balloon and the bounded neighbouring shape

A symbolic link can encode a choice between complete pointers. For a
loop-carried pointer whose incoming load reads a fixed displacement from
that pointer, expand both arms of each recognized choice, from both seeds
and loaded links. Retain the object and offset together. Read the next slot
from every concrete target and continue until no new target appears. Every
slot must fit in a known allocation. An unexplained leaf rejects the
whole closure. Repeated terms and cycles need only one expansion.

The arbitrary header ranges over every complete pointer collected this way.
For induction, the initial pointer belongs to the domain and every possible
link read from the domain leads back into it. Forgetting correlations
between successive choices can enlarge the domain. The existing lifetime
audit, write footprint and final slot reloads still apply. In particular,
each reload from the state after all havoc must equal the original symbolic
pointer under the header guard, including provenance. Thus a call or alias
that changes a slot can invalidate the closure even when the initial choices
are all concrete. A changing slot would need a separate preservation proof
for its set of possible targets.

In vmw_balloon the first unresolved pointer is the **seed** of
`vmballoon_pop`'s `.pn1` phi, loaded before the loop from the adapter
argument `b`. The current term does not decompose into a finite choice of
known object/offset pairs. The refusal precedes traversal of any successor
from that seed. No post-havoc check can certify a domain missing its initial
values. The step at k = 1 still holds before this inner transition is tried.

## Regression results

Both verifier widths give the following results with the unreach-call
property. Each native column is a host LP64 Clang ASan+UBSan execution.
The first nondeterministic result selects the initial edge. Subsequent
results keep the loop running long enough to visit the successor of c.
Native exit 77 is the harness implementation of reach_error. All six
executions have empty sanitizer logs. Leak detection was disabled because
LeakSanitizer cannot use ptrace in the test environment. Clang 21 also linked
all three ILP32 sanitizer binaries, but the environment stopped each with
SIGSYS on execution. The ILP32 verifier results are independent of this
native limitation.

| kinduction_symbolic_links case | Baseline | Revised | Native via b | Native via c |
|---|---|---|---|---|
| safe | UNKNOWN through 8 | SUCCESSFUL by induction at 1 | exit 0 | exit 0 |
| false | FAILED | FAILED at 2 | exit 0 | reach_error |
| unknown | UNKNOWN at 1 | UNKNOWN at 1, write to an object that may hold pointers | exit 0 | reach_error |

The false twin fails only after following a.next to c and then c.next to d.
The neighbour starts with c.next pointing back to a and can rewrite it to d.
Its one-iteration base misses the error and the revised step refuses the
write. The native execution takes the second iteration.

Both drivers reached the deadline without a verdict on each revision.
Kbic last started base k = 3 and vmw_balloon last started base k = 11 on
both. The latter's successful k = 1 step covered only part of the proof.

Follow-up issues: #1594 stays open for kbic (an access-site index range proved across callback and loop effects) and vmw_balloon (complete seed and successor domains with inductively preserved link membership).
