# Base-case stack layout cost

The stack-summary review found no wrong verdict, but measured base-case driver
regressions before any induction step ran. Locktorture grew from about 1.7 to
5.7 seconds; digitv, cxusb and ubi also slowed. This continuation keeps the stack
summary proof rules and changes when the exact base pays for physical reuse.

## Cause

The reproduction uses main 513e994cb and the committed stack continuation
ad28d177a. Locktorture takes 1.51 versus 4.61 seconds, with its pre-fix walk using
316 MB and solve 474 MB, against main's 115 and 119 MB. It builds 190 objects and
193 encoder symbols. The first base counterexample already ends verification.

Tracing shows 28 stack allocations. Several implicit argument areas are exposed
by construction. An abstract heap free can include those objects in its candidate
set, especially when invalid-free checks do not count for the selected property.
Memory::setLive then updates its monotone expired-stack flag for those candidates.
No actual exposed automatic local has returned, yet subsequent newLocal calls
activate reuse for every later stack object. Private formatter locals also become
potential replacements reachable through older integer addresses. Once symbolic
heap sizes have disabled bounded layout deferral, this adds pairwise layout work.

Merely leaving the layout queue unpublished did not fix this case. Restricting
the base capture predicate alone also did not fix the false lifetime trigger.
Structural dump-only base formulas are identical, 27,603 bytes, because dump-only
joins and simplifies different obligations. They do not represent the normal
individual check's cost and cannot establish equal runtime work.

## Change and soundness

Heap free retains its invalid-free checks, heap ledger and abstract dead-state
update. It does not report an ended automatic lifetime to the physical stack
reuse policy. Freeing a non-heap object is not a valid way to end its automatic
lifetime. Actual return and llvm.lifetime events still report that end. The
memory unit distinguishes these events while checking that the existing abstract
dead bit still changes on the invalid-free candidate.

Capture analysis, runtime-sized storage tracking, PointsTo partitions and step
admission remain unchanged. Private runtime-sized storage still uses physical
reuse where address-space capacity requires it. A separate address-observation
experiment did not improve digitv and was discarded.

Variadic argument areas and by-value copies now pass their allocation-time state
to the existing memory API. Without that state, a newly placed argument area
assumed that every older stack object was alive. It therefore added separation
even against already returned activations. With the snapshot, only overlapping
lifetimes need that pair. Step guards on implicit argument storage remain intact.

Bounded stack placements can also remain lazy. Each reusable object records the
dead-array snapshot and bound at its allocation. When addresses become observable
in either order, the newer allocation's snapshot decides whether lifetimes
overlapped. An ancestor that dies after that allocation still excludes overlap;
a previously expired extent can be reused. Small objects whose addresses are not
observed retain the existing bounded-layout deferral. Symbolic/unbounded layouts
keep their capacity constraints.

A saved integer address may reach a private replacement local. Its physical
extent is then observable indirectly and must still exclude other live objects.
The change therefore keeps the existing replacement-visibility rule rather than
omitting those constraints from every syntactically private local. A unit checks
both orders of deferred observation and verifies that address-independent
allocation does not prematurely publish the bounded layout queue.

## Avoid paying for irrelevant separation pairs

The ordinary Bitwuzla base backend now defers guarded pairwise separations. It
first solves a relaxation. UNSAT of that relaxation proves the full query UNSAT.
For SAT, it evaluates every pending guard and range endpoint in that model. Every
violated live-pair separation is asserted in its original guarded form, and the
same assumptions are solved again. SAT is returned only after all pending pairs
are satisfied. Missing model values or new obligations during validation force
an eager flush. Other backends and induction queries retain eager separation;
SMT dumps materialize all separations before printing the formula.

This avoids constructing comparisons for pairs that the model already separates,
without a syntactic guess about which addresses may be observed. Small unobserved
bounded objects also retain the existing delayed-layout behavior. Pending pairs,
eager state and ordering conditions belong to constraint checkpoints. Prefix
obligations refined inside a popped suffix remain pending; suffix-only ones are
removed. Every Terms builder sharing a backend is registered and validated.

An exhaustive ordered/unordered placement split lets the base solver first ask
for ordinary ordered placements. This is a query assumption, not a constraint on
program executions: the second case is its complement. A validated SAT in either
case is a counterexample; a proof requires both cases UNSAT. The combined core
contains the caller's original assumptions. Both cases and refinement retries
share the caller's original timeout. The split does not recover digitv's original
solve time; no numerical address-reuse execution is removed to improve timing.

## Validation

All four measured drivers retain their expected FALSE verdict. Final frontend
wall seconds, main versus branch: locktorture 1.59/1.64, digitv 3.55/5.31,
cxusb 48.38/59.80, ubi 95.04/69.86. Locktorture uses a quiet repeat after CTest;
the first final pair had a 1.189-second frontend preparation outlier. Its quiet
base walk/solve is 0.444/0.098 seconds, against main's 0.457/0.110, and memory
is restored to 112/118 MB. Before the fix
that base used 316/474 MB. Ubi's solve drops from the pre-fix 107.704 seconds to
62.055, against main's 87.431; peak falls from 3157 MB to 2198 (main 2771).

Cxusb's first base matches main within measurement variation. Its remaining
wall gap principally includes two additional inconclusive induction walks,
3.998 and 4.450 seconds. This is distinct from the locktorture base regression.

Digitv remains slower than main: walk/solve 1.699/3.160 versus 1.721/1.438 seconds.
Walk memory returns from 206 MB before the fix to 188 MB (main 190), and solve
peak falls from 469 to 372 MB (main 322). An instrumented check validates 440
pending pairs with no violated pair and only 0.019 seconds of validation. Its
remaining cost is in the backend query, not separation refinement. This does not
identify the exact expensive array/provenance term. Omitting private replacement
visibility would invalidate the saved-integer-address unit and is not a fix.
The remaining digitv timing regression is explicitly unresolved.

All 12 probe gains still change UNKNOWN on main to SUCCESSFUL on the
branch at both pointer widths (24 runs each). Seven independent review sources
also agree between ad28d177a and the branch at both widths (28 runs), including
reuse_addr_shallow FALSE, alloca_revive TRUE and dangling-after-return FALSE.
Native Clang AddressSanitizer/UndefinedBehaviorSanitizer runs agree on the three
critical probes: assertion failure, normal return and stack-use-after-return,
respectively. Native execution covers the host ABI only.

The extended memory unit passes, covering lifetime snapshots, both observation
orders, conditional objects, assumption changes, plain checks, eager dumps,
rollback, multiple builders and eager fallback. The focused suite passes
142 checks with four existing FUTURE skips. Both full CTest halves pass:
4,523 tests in 220.49 seconds and 4,522 tests in 180.90 seconds, zero failures
(62 and 65 existing skips).

No summary aliasing, weak-update, PointsTo partition, recursion, implicit-storage
admission or historical memsafety guard is relaxed. The larger loop-owned stack
generation mechanism remains outside this change, as recorded in the preceding
stack-summary survey. The remaining solver cost has not been attributed
sufficiently to claim its complete removal. The digitv solve time remains above main (5.31 s against 3.55 s).

Follow-up issues: none
