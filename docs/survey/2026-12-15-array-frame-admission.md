# Array frame admission after #1807 (#1799)

Main already has the one-step access proof from #1807 and the shape
removals from #1833, so the original blanket refusal of calls and
pointer-reached arrays is gone. This change closes the remaining admission
gap around that proof, rather than introducing a second frame prover.

## Remaining syntactic gates

A direct pointer dereference receives `__vereda_check_deref` instrumentation,
but the driver inserts it only when memory safety is checked, so under
unreach-call the summary matcher never sees it and needs no change.

The bounded-inner-loop gate reused `boundedBackedges`, which estimates
concrete unrolling work and refuses every defined callee. A two-iteration
inner loop calling a one-load helper therefore failed admission, despite
having a constant bound and pointwise effects. Summary admission now asks
SCEV for the constant maximum backedge count directly, within the existing
256-backedge support limit. The effect audit already traverses the call
graph and queues callee loops for the same bound check. Recursion remains
unsupported. Explicit unwind and pragma limits are still checked. The trial
walk must finish without path cuts or truncated inner loops before the
solver can admit the summary. No assumption of successful completion is
introduced by the bound query.

## Why the proof is sufficient

The probe executes iteration k with the loop-entry memory and the exact
SCEV header values for k. Before each memory operation it records its guard,
address, byte width and direction. Stores must target the proposed cell k.
Loads must avoid every other iteration cell j, with j in the summarized
range and j unequal to k. Modular byte distances account for partial and
wrapping overlaps. Only an unsatisfiable violation query admits the loop.
The static affine case already discharges these conditions directly.

Consider the first interfering access in a concrete iteration. All earlier
accesses are independent, so they read the same values and compute the same
guards and addresses as the entry-memory probe. The interfering access
would therefore satisfy the probe's violation query. This proves the
entry-memory execution describes each iteration. The final memory lambda
composes the last guarded store, preserves an unwritten cell, and retains
the iteration's checks and per-iteration nondeterministic choices.

Equality of the final value at j alone is insufficient for the
read restriction: a neighbour read can feed only an assertion, and a store
can write back the old value. Keep the access proof. The general header
write set and provenance-preserving havoc from #1798 serve arbitrary-header
induction; havoc of the summary input would discard values needed by its
exact result. Reusing that havoc is not necessary for these admission fixes.

## Coverage and scope

The new shared test body calls a bounded updater, which in turn calls a
pointer-reading helper. An own-cell store anchors the layout before a
second pointer store, so the pointer twin violates the write obligation
itself rather than merely proposing a shifted layout. The safe body updates only its own element twice,
giving 3 from zero, and preserves a sentinel outside the written range.
Three twins change one access: an indexed predecessor read, a pointer write
to the successor, or a predecessor read in the helper. Each twin must
refuse the summary and expose a genuine reach-error call, with enough
unwinding to finish. All four tests select the unreach-call property at
both pointer widths.

The removed scalar shapes do not become redundant because of this change.
Count-only outer loops still need exit/header recurrence composition across
the inner loop. Nested, quadratic and coupled accumulators depend on prior
iterations; proving an array frame supplies no scalar recurrence for them.
The bitwise cases from #1760 additionally need arithmetic reasoning about
the scalar update. Their old specialized routes are already absent. See
the [original frame survey](2026-12-13-array-frame-proof.md) and the
[shape-removal survey](2026-12-14-remove-shape-code.md) for historical results.

The fixed sample contains 30 C files at both widths, 60 configurations.
Against main, only the safe test changed: two unwinding
failures became successful proofs with one array summary each. The other
56 answered configurations retained verdicts, summary counts and unwinding
status.

| Family | Configurations | Observation on both binaries |
| --- | ---: | --- |
| Existing pointwise and interference controls | 22 | Same 10 successful and 12 failed verdicts, same 12 summaries in total |
| New bounded-callee tests | 8 | Safe pair gains a summary and a proof; six neighbour controls still fail without summaries |
| Count-only outer/nested, scalar nested/quadratic/coupled, bitwise | 30 | Same 2 successful and 26 failed verdicts; 2 without verdicts; same 24 summaries, including summaries of inner loops |

Thus none of the removed scalar shapes gains a replacement outer-loop proof
from these fixes. Failed verdicts at the sample's explicit bounds may be
unwinding failures; they do not claim the source property is false.

All eight new tests pass. With an unwind bound of two the safe source
refuses the summary at both widths and keeps the unwinding failure. Natively
under ASan+UBSan at 64 bits the safe case exits zero and each twin reaches
its error, without sanitizer findings. `ctest -L vereda` passes.

Follow-up issues: #1834 (summaries with live checks), #1903.
