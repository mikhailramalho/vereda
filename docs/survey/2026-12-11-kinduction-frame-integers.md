# Frame-local integer addresses in the induction step

Issue #1407, 2026-12-11.

## Soundness before implementation

The proposed use-only restriction is necessary but insufficient for arbitrary
integer arithmetic. Memory::fromAddress is an address lookup over all exposed
objects, not a provenance-preserving inverse of ptrtoint. An unbounded offset
can turn a local address into a global address, even when the resulting pointer
is used only by a store in the callee. Ignoring that store in loopWrites would
leave the global unhavocked and could prove a false property. Escaping integer
values also retain the stack-slot reuse problem described in the #1373 survey.

The implementation admits a narrower, proved subset. Every integer-to-pointer
conversion must have a full pointer-width ptrtoint of this static alloca (possibly
at a constant nonnegative GEP offset), followed only by additions/subtractions
whose unsigned offset intervals remain within the allocation, including one past.
LLVM known bits may bound an independent offset; no path assumptions or overflow
flags supply the bounds. Integer values may feed only these arithmetic operations
and same-function inttoptr instructions. Recovered pointers may only feed same-frame load/store addresses,
GEPs and bitcasts: storing them, returning them, comparisons and calls remain
refused. Ordinary pointer-only uses retain LLVM capture tracking. Arithmetic that loses the local root remains refused.

Memory::allocate and ensureLayout place stack objects in disjoint nonwrapping
ranges with a gap, including dead objects. Stack objects do not use the heap-only
freed-address reuse mechanism. anyIteration changes bytes and phi values, not
object existence, layout or sizes. Consequently an address proved between this
alloca's base and its one-past end cannot resolve to a different modeled object
where the allocation executes, including in the arbitrary state: fromAddress's direct-base path and exposed-object scan
both select this alloca. This does not assert that arbitrary integer addresses
have local provenance. The range proof is required before loopWrites can omit
such a store from the pre-state havoc.

No address-bearing value survives the frame under the capture audit. The object
is born after the arbitrary header and dies on return, so no previous frame's
omitted object is reachable through these SSA chains. The step's fresh disjoint
stack addresses cannot affect observations because addresses cannot escape or be
compared. Ordinary pointer accesses retain their existing object provenance.

## Implementation and validation

analysis/writes.cpp supplies the shared capture and bounded-address proofs;
inductionCalls uses the capture proof and loopWrites uses the destination proof.
An integer-derived store is omitted from pre-state havoc only when its target is
proved to be the callee local. Both the known-object and extended write policies
are covered. The new C regressions run at both pointer widths: the safe buffer
case changes from UNKNOWN to an induction proof at bound 1; the six-iteration
bug remains FAILED and now has an available step. Integer-global escape,
recovered-pointer escape and unbounded offsets remain UNKNOWN with the allocation
refusal. All five compile and run with native ASan/UBSan (64-bit): the unsafe
case reaches reach_error on iteration 6 and the safe cases exit normally.
Leak detection is disabled because LeakSanitizer cannot inspect sandboxed
processes; address and undefined-behavior checks remain enabled.

The requested CTest halves pass: 0 failures out of 2,086 tests (143.63 seconds,
3 skipped) and 2,085 tests (171.08 seconds, 2 skipped). The targeted extended-write
unit test and ten C regression runs also pass.

## Measurements

The supplied ldv34.txt contains 400 tasks, not 34. Every listed task is measured
with unreach-call.prp, --incremental-bmc --k-induction, its YAML data model, a
30-second wall limit including compilation, and ten tasks at a time on CPUs
20-39. Final before/after runs are sequential and use binary snapshots beside
the same LLVM 23 library models. An initial baseline without adjacent models and
an overlapping replacement setup run were discarded; neither enters the table.
Forty YAMLs describe another property; their historical filenames state
true-unreach-call. The remaining 360 declare the unreach-call expectation true.

All 400 tasks retained their individual verdicts: 143 SUCCESSFUL, 4 UNKNOWN,
253 timeouts, and zero FAILED answers or execution errors before and after.
All returned safety answers agree with the unreach-call expectations. The
allocation-first count falls from 36 to 27: five tasks now reach an external-call
refusal and four a foreign-callee-pointer refusal. A tenth timeout (penmount)
prints an external-call refusal only after the change; before it printed no
refusal within 30 seconds. This timing difference is separate from the nine
allocation admissions. No new benchmark verdict is obtained within the limit.

| First refusal message (without `unsupported:`) | Before | After |
|---|---:|---:|
| k-induction with an external call in the loop | 106 | 112 |
| a loop transition copying or storing pointers through an unplaced root | 1 | 1 |
| k-induction with allocation in the loop or its calls | 36 | 27 |
| No refusal message | 221 | 220 |
| a loop transition writing through a foreign callee pointer | 27 | 31 |
| a loop write through an integer-derived pointer | 5 | 5 |
| a loop transition with a pointer phi and an indirect call | 1 | 1 |
| k-induction needs one unnested loop, entered once | 1 | 1 |
| a loop transition writing an object that may hold pointers | 1 | 1 |
| k-induction with a lifetime-changing intrinsic | 1 | 1 |

Only each task's first refusal is counted. The no-message row includes all 143
SUCCESSFUL and 4 UNKNOWN answers, plus 74 before/73 after timeouts.

All 400 verdicts are unchanged. The nine tasks that no longer stop at the
callee allocation stop next at an external call (allocation, #1440 and #1408)
or at a write through a callee's pointer.

Follow-up issues: none new; external calls and allocation in the loop stay with #1408 and #1440.
