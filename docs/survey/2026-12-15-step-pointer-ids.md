# Step pointer IDs from stores and transfers (#1792)

## Status on the reviewed main

The requested safety mechanism is already present at main revision
`7f8bbd88a`, following the general arbitrary-header work for #1782.
Adding a second safety havoc implementation would duplicate that
mechanism. Investigation did expose a remaining provenance-classification
gap in its external-call precision optimization. The
[arbitrary-header survey](2026-12-13-arbitrary-loop-headers.md) explicitly
records that safety stopped using the old write-admission rules.

`Walk::anyIteration` dispatches safety induction to `inductionState`
before reaching `analysis::loopWrites` or its possible-provenance-store
refusals. The remaining refusals belong to the older transition model,
which still serves termination. They do not demonstrate refusal of the
safety step described by this issue.

## Remaining integer-store gap and exact fix

`headerWrites` previously set `addsEdges` for non-integer stores but
accepted every integer-typed store as edge-free. A short pointer
`memmove` lowers to a pointer-width integer load and store, so its type
does not prove that it cannot introduce an object ID. The same applies
to `ptrtoint`, arithmetic on pointer-derived integers, and values passed
through callee formals and returns.

This matters when `inductionState` tries to reuse a closed external-call
alphabet computed from entry memory. A new ID stored into a reachable
slot can let a later call reach another object. Reusing only the entry
closure violates the premise of `havocLoopCall` and can replace a wider
header state by a narrower, uncertified one. The ordinary all-ID header
havoc already covers the store; the closure optimization must not undo
that coverage.

The fix applies `storedProvenance` to every store after `scanHeader`
has collected the complete call-site graph. Pointer-derived expressions
and uncertified loads can add edges. Fresh scalar nondeterminism and
expressions proved scalar through every callee actual and return remain
eligible. Existing edge flags are only strengthened. No pointer identity,
check or history obligation is removed.

A load-only refusal lost two existing printf-loop proofs. The safety
certificate therefore also admits a closed set of private scalar globals.
Each cell must have a literal integer or floating initializer, only full,
simple loads and stores of its exact type, and no escaping address use.
Every writer in the entire module contributes its value dependencies,
including writers outside the current loop. All referenced cells must
pass the same audit. Assembly, thread-local or externally initialized
storage, aliases, partial accesses, unknown sources and pointer-valued
initializers fail the certificate.

The cell invariant uses an execution-wide caller proof. For an argument
of a private function, every direct module call contributes its actual,
including calls before or after the loop. Captured or externally callable
formals remain uncertified. Loop-only argument proofs remain separate;
the visited sets distinguish these contexts, so a scalar loop actual
cannot hide a pointer-bearing prefix actual. Returns preserve the same
proof context.

This is a simultaneous inductive invariant, not a guess from scalar
LLVM types: the initial cells contain no IDs, and a first pointer-bearing
write would require a pointer-bearing source that the dependency audit
rejects. A visited set closes cycles among certified cells without
unfolding their numeric recurrences. The two printf proofs are restored
at bound one. There is no object-count, traversal-depth or time cutoff.

The analysis regression copies a pointer ID through an `i64` load/store
and includes an opaque call. Before the fix the old write analysis says
that the store may carry provenance, but the safety header analysis says
it adds no edges; the new assertion aborts. After the fix it passes.
Additional analysis cases check a scalar recurrence, a pointer-bearing
writer outside the loop, mutually dependent scalar cells, an escaped
cell address and an integer initializer carrying a pointer ID. A paired
caller fixture checks scalar and pointer-bearing prefix actuals to the
same private writer called with a scalar inside the loop. No
concrete wrong SUCCESSFUL was demonstrated by the bounded source sample;
the reproduced failure is the violated closure certificate.

## Existing mechanism and obligations

`analysis::headerWrites` scans stores, atomic updates, memory intrinsics,
ordinary transfers and expanded callees. It collects destinations across
call sites. A destination loaded from a pointer slot needs special care:
the slot's initial contents alone cannot describe destinations after a
store introduces a different pointer. The walker snapshots slots and
`Memory::havocHeader` checks the complete destination union against them.
An overlapping write, unplaced root, or unexplained value widens the
write set to all mutable objects.

For a fixed whole pointer store, the header can choose the complete
stored bits and ID together or retain the entry bytes. The new target
is added to the destination union if that slot supplies an indirect
write. Overlapping slots defeat that precise case. Transfers and other
unresolved writes instead receive arbitrary data and per-byte pointer
tags, over all existing object IDs, integer provenance and the tracked
uninitialized tag. IDs of private objects are included; field partitions
are storage rather than independent pointer identities. Byte choices
are independent, so partial and overlapping transfers do not assume a
whole-pointer last writer. This is an overapproximation of reachable
states, not a claim that arbitrary tag/bit combinations are reachable.

Allocation sites have historical summary tags. Observations that need
a distinct old generation remain open obligations and cannot prove
safety merely by merging old allocations. Initialization flags, when
tracked, become arbitrary for written objects, including copies that
can reset a previously initialized byte. Objects outside a certified
write set retain their state. A satisfiable step never reports FAILED;
only a reachable base execution may establish the counterexample.

## Design boundary for the remaining termination path

Removing the old termination refusal alone would be unsound: its scalar
havoc neither introduces the stored ID nor closes later indirect write
destinations over that ID. A future termination change can reuse the
finite existing-object alphabet only after excluding unmodeled allocation
and lifetime changes. It must close the destination union over every
pointer-producing store, including integer-carried provenance, and every
transfer source, without a depth or object-count cutoff. Widening writes
to every mutable object is a sound fallback when a finite precise union
cannot be certified. Copy initialization flags must become arbitrary.

Ranking proofs also depend on their pointer recurrence and link-slot
invariance checks. Those checks must be retained and revalidated against
the complete post-havoc plan; they cannot be inferred from the entry
memory. Historical allocation tags cannot establish distinct-node ranks.
This is separate from admitting safety steps, which already use the
arbitrary-header mechanism above.

## Focused regressions

The new safe and FAILED twin each run at both pointer widths, with a
pointer store and with a `memmove` of a complete pointer. An aggregate
slot keeps the pointer in memory rather than promoting a scalar global
to an SSA phi. The slot initially names `other`. Iteration five introduces `x`,
which was absent from the slot's initial value; subsequent indirect
stores must cover `x`. The safe case saturates the pointee at one. The
FAILED twin increments without saturation and calls `reach_error` on
the sixth iteration. No undefined helper supplies the violation.

On both the supplied main binary and this build, direct stores prove at
bound one and transfers prove at bound eight. The FAILED twins reach
the error after the sixth update; the incremental base reports them at
bound eight. No configuration reports an unavailable step. An IR dump
confirms that the aggregate pointer store and loads remain in memory.
The short `memmove` lowers to a pointer-width integer load and store,
so the transfer variant also checks integer-carried pointer provenance.

The comparison includes the eight new configurations plus LP64
safe/FAILED pairs for the existing `kinduction_havoc_` families `copy`,
`struct_copy`, `slot_swap`, `integer_offset`, `move`, `split`,
`checked_set`, `indirect`, `heap_slot`, `phi`, `heap_carry` and `atomic`.
Each uses its test flags. The final comparison additionally includes
both widths of safe/FAILED pairs for `kinduction_external_forward`,
`kinduction_external_argument`, `kinduction_external_return` and
`kinduction_havoc_integer_call`, covering scalar forwarding and the
external-call path. Both widths of `kinduction_printf_safe` and
`kinduction_printf_format_unknown` are included after the scalar-cell
refinement. All 52 configurations agree between the supplied main binary and the
fixed build: 28 SUCCESSFUL and 24 FAILED, all matching test expectations.
There are no wrong or lost answers, UNKNOWNs or timeouts in this sample.
The comparison is a verdict check, not a performance measurement.

Every new configuration compiles with Clang 21 and ASan plus UBSan,
without the verifier's address-space cap. The four LP64 executions
match their expectations with no sanitizer diagnostics: safe returns
normally, while a native definition of `reach_error` exits with a
reserved nonzero status. All four ILP32 executables receive SIGSYS
without diagnostics. A plain ILP32 program returning zero also receives
SIGSYS, so native ILP32 execution is unavailable in this environment;
no native ILP32 agreement is claimed. Verifier checks at ILP32 pass.

Both final ctest halves completed all 6,508 selected checks: 6,283 passed,
225 skipped and none failed. Half one has 3,141 passed and 113 skipped;
half two has 3,142 passed and 112 skipped. Completed tests were retained
when a batch reached its outer limit. Both accumulator-summary widths
reached their regression timeout on isolated replay and remain
unverified. The configuration-runner unit passed alone at its unchanged
limit after a parallel timeout. All eight new source configurations and
the analysis regression pass in the final checks.

Follow-up issues: scalar provenance certificates for stack cells, partial accesses and callee-mapped addresses; precise provenance alphabets and pointer/offset invariants for termination transitions; distinct historical allocation generations under #1782; native ILP32 sanitizer validation in an environment permitting 32-bit executables.
