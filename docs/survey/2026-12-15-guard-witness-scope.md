# Guard witnesses after arbitrary safety headers (#1718)

The December 12 ledger describes a different safety transition from this
checkout (`7f8bbd88a`). Issue #1798 replaced that transition before this
investigation. This is therefore an investigation and a testable design for
the remaining witness work, not a claim to have found 66 false proofs.
No production check is removed or weakened.

The explicit list in #1718 identifies 48 manifest entries: fourteen closure
entries, **seventeen**, rather than sixteen, applicability entries, eleven
refusals, printf, four prefix predicates and driver invalidation. The ledger's
fourteen closure names exclude `closure-width`, whose anchor is the same as
`closure-binding`. The issue's headline count of 66 does not match this list.
This investigation follows the named entries rather than inventing eighteen
additional targets.

## Thirty legacy entries are outside the safety induction transition

`Walk::anyIteration` immediately returns `inductionState` when `opts.induction`
is nonzero. That branch precedes pointer-root discovery, `analysis::loopWrites`,
`Memory::loopScalarObjects`, scalar havoc and prefix narrowing. The sole
production call to `loopScalarObjects` is below that branch. `loopWrites` also
has only that production caller; its `Writes::mapFormals` and printf flag are
not the new `headerWrites` analysis. All thirty historical anchors below still
occur exactly once in their source files, but none is in the current safety
mutation manifest. This is a call-path argument, not an inference from an
unchanged verdict.

| Historical entries | What the legacy transition protects |
| --- | --- |
| closure-array | Complete enumeration of root provenance arrays |
| closure-integer-pointer, closure-integer-object | Integer-derived pointers before and after projecting object identity |
| closure-outside | Null and outside-program root alternatives |
| closure-constant | Constant or nonexistent destination objects |
| closure-unknown | Unexplained symbolic root identities |
| closure-scalar | Pointer tags hidden among scalar provenance alternatives |
| closure-storage | Unexplained destination provenance arrays |
| closure-known | Known cells as well as backing arrays |
| closure-field | Every field storage object |
| closure-shift | Provenance of partitions holding wider elements |
| closure-fill | Constant-array provenance |
| closure-stored | Provenance in array store overlays |
| closure-copy | Captured provenance arrays below copies |
| havoc-refusal-05 | Bound incoming pointer-phi roots |
| havoc-refusal-13 | Alloca ownership across loop contexts |
| havoc-refusal-15 | Bound destination objects |
| havoc-refusal-16 | Representable initialization snapshots |
| havoc-refusal-20 | Garbage provenance in the closure plan |
| writes-refusal-04 | Address spaces while traversing actual expressions |
| writes-refusal-05 | Foreign call/freeze instruction roots |
| writes-refusal-06 | Pointer formal type and address space |
| writes-refusal-08 | Availability of a compatible actual argument |
| writes-refusal-10 | Address spaces while traversing formal dependencies |
| writes-refusal-11 | Foreign instruction roots after formal mapping |
| printf-external-effect | Implicit format-call effects, beyond explicit count stores |
| prefix-limit-width | Representable symbolic backedge-count width |
| prefix-object | Prefix start and destination object agreement |
| prefix-no-assume | SCEV facts unavailable to the walked transition |
| prefix-first-iteration | Common prefix index covers every retained earlier iteration |

These checks are **not globally redundant**. The legacy path remains in
termination transitions and finite-exit coverage for nested ranking proofs.
A safety test whose inductive header now uses arbitrary data and provenance
cannot establish the necessity of one of these old scalar-havoc restrictions.
Removing them on the strength of the new safety results would be unjustified.
Likewise, an address-space example now tests the new header refusal, not the
old formal-mapping refusals. A wider counter cannot bypass the dispatch.

Safety now uses `headerWrites` and `havocHeader`; unaccounted destinations
widen the write set rather than silently preserving their old contents.
Their independent obligations include destination unions, source-slot
stability, provenance alphabets, initialization and historical identities.
The finite-header-choice survey and current mutation manifest already target
that mechanism. Restoring the old 134-entry manifest would test the wrong
implementation.

## Applicability: two soundness redundancies, fifteen unresolved source witnesses

The remaining seventeen applicability entries still target `Walk::evaluable`.
Well-formed output from a generator does not prove that all of these checks
are redundant: one shared candidate list can be visited at several headers,
and an instruction outside the header may not denote the same state predicate
on every arrival. Entry and preservation validation require that consistency.

Two particular mutations do preserve a well-defined state predicate:

* `candidate-terms`: with the other checks intact, an empty sum is zero at
  the validated width. `holds` explicitly handles the empty normalized sum,
  both for singleton equality and general ranges/remainders. The optional
  signed antecedent is invariant and available at the header. A false
  constant claim is refuted at entry; a true one cannot strengthen the step.
* `candidate-allowed`: this mutation infers the width from the first
  coefficient when the allowed list is empty. Empty terms still fail the
  next check; every coefficient and input still has to fit that width.
  Membership in an empty union is false. With an antecedent the predicate is
  its negation, again invariant and independently checked. Thus accepting it
  cannot introduce an unchecked hypothesis.

These are soundness arguments for the exact manifest replacements, not a
proposal to relax the representation contract. The tests retain rejection
as the intended API behavior. Pointer, witness and product proposals return
before these predicates. Generated prefix proposals have both empty terms
and empty allowed ranges: removing either guard alone still rejects them
through the other condition (or zero width). Thus the argument does not
reinterpret a written-prefix claim as an affine predicate.

| Other applicability entries | Boundary requiring direct coverage |
| --- | --- |
| candidate-header | Candidate belongs to this loop, not another header |
| candidate-range-width | All allowed ranges use the sum's width |
| candidate-coefficient | All coefficients use the sum's width |
| candidate-global-width | Loaded global contents use the sum's width |
| candidate-width | SSA integer inputs use the sum's width |
| candidate-dominance | Non-header instructions are available before the header |
| candidate-kind | A non-instruction input is an argument or integer constant |
| candidate-modulus | Remainder width agrees and its divisor is nonzero |
| candidate-signed-width | Signed comparison is not encoded on Boolean terms |
| candidate-condition-invariant | Antecedent values do not change in the loop |
| candidate-condition-dominance | Antecedent instructions are available at entry |
| candidate-condition-owner | Antecedent arguments belong to the loop's function |
| candidate-product-header | Product proposal belongs to this loop |
| candidate-product-types | Product operands have the same integer type |
| candidate-product-dominance | Product inputs are available before the header |

The new `candidate_applicability` unit test injects malformed candidates into
the public walker interface. It checks nineteen rejection shapes (including
both invalid modulus cases and a noninteger product) and three valid acceptance
controls, under 32- and 64-bit data layouts. Each is paired with a safe loop
and a loop whose counter can reach 50. Rejected candidates must have no
candidate-check index; the program error must remain SAT in the false loop
and UNSAT in its safe twin. The unconstrained solver must remain SAT too,
preventing vacuous success from leaked constraints. Positive controls cover
ordinary, conditional and product proposals, preventing blanket rejection.
There are eighty-eight walks in total. This is consumer-contract coverage, **not**
a source-language false-proof kill and not evidence of logical necessity
for every rejected shape.

The new C pair `kinduction_candidate_contract_{false,safe}` independently
tests a well-formed but false proposal. Its assertion-shaped defined function
is a no-op. The false twin reaches `reach_error` on its 51st body visit;
the safe twin resets the counter before its forbidden header value. Both
use unsigned arithmetic and the unreach-call property at both widths.

## Retired-candidate invalidation

The old `driver-retired-candidate` anchor was replaced by
`stepHolds[j] = stepsHold = holds && !restart`. Here `restart` combines
candidate-list changes with removal of newly proposed claims at retired
headers. The current mutation removes both reasons at this assignment.
The separate `solvedDepth`, `stepSettled` and list-propagation logic still
invalidates some such results. A changed list can restart the round even
when the assignment guard is gone. An experiment must therefore identify
which restart actually prevented a proof; sequential loops alone are not
a witness.

## Design for the remaining experiments

Keep three outcomes distinct in the mutation runner: a source FALSE-to-TRUE
proof, a rejected malformed interface value, and code outside the exercised
property's transition. Only the first belongs in the false-proof CI gate.
The contract test supplies the second outcome without relying on accidental
candidate-generator bugs. Do not count crashes or assertion failures as
source false proofs.

For the thirty legacy entries, build a termination-property mutation matrix.
Use a symbolic finite first loop so `iterateRest` actually uses the legacy
transition, followed by an infinite loop enabled by a late memory value.
The FALSE execution must retain that infinite suffix. Its safe twin must
terminate for every input. Exercise each provenance representation through
the memory interface first, then retain only representations reachable from
C. Record a reached guard and a changed transition before searching for a
changed final verdict. This is separate from the safety witness matrix.

For the fifteen remaining applicability entries, first remove the exact guard
in a disposable build and run the injection test. Acceptance, a type error
and an encoding refusal are different outcomes. Then trace each accepted
shape back to a real producer and a reachable header; if no producer can
emit it, prove that producer invariant rather than fabricate a C witness.
Type correctness alone is insufficient for the header and dominance checks.

For retired candidates, instrument the proof round in a disposable build
with the candidate identity, its header, base evidence and every restart
reason. Target a newly proposed scalar claim at an already retired header
which is erased back to the previous candidate list: a list-difference
restart would otherwise mask the guard. Validate both the base error and
the claimed step using independent solver queries before promoting a
source pair into the mutation gate. No unchecked claim may be retained to
make an experiment pass.

## Validation

The requested LLVM 23 configuration and Ninja build pass. The consumer unit
and all four C RUN lines pass. A 30-source sample at both widths gives sixty
paired configurations with main: forty-six FAILED and fourteen SUCCESSFUL,
all matching their expectations and with no changed or lost answer. The
sample includes legacy guard tests, their current header-choice replacements,
and safe/false arbitrary-havoc pairs. This is verdict validation, not a
performance measurement.

The disposable pristine and `driver-retired-candidate` builds both give
FAILED on both RUN lines of `kinduction_sequential_drop_false`. The mutation
controller correctly reports an unnoticed mutation; no new driver kill is
claimed.

Both new C sources compile with Clang 21 and ASan+UBSan at both widths.
Native 64-bit runs exit normally for the safe twin and reach the error for
the false twin, without diagnostics. Clang 23 has no i386 ASan archive in
this environment. The Clang 21 instrumented 32-bit executables stop with
SIGSYS, as does an independent empty 32-bit main without sanitizers.
The instrumented twins additionally pass their expected exits under
qemu-i386, but the requested **native** 32-bit execution remains unverified.
LeakSanitizer tracing is disabled; ASan and UBSan remain enabled.

Both requested CTest halves reached their 295-second outer limit. Completing
only unfinished tests, and rerunning two existing native ASan helpers with
only their verifier/exporter subprocess capped, covers all 6,505 label tests:
6,280 passed, 225 skipped, and no unresolved failure. The initial blanket
cap on CTest incorrectly prevented those native helpers from reserving ASan
shadow memory; neither needed a source change. Two existing FUTURE
accumulator runs reached the normal test-runner timeout and were skipped.
The initial failures, continuations and corrected helper runs are retained
separately; REPORT.md records the exact CTest summary lines.

Follow-up issues: termination-property mutation witnesses for the thirty legacy transition guards; source false-proof witnesses or producer-invariant proofs for the fifteen remaining applicability guards and retired-candidate invalidation; native 32-bit sanitizer execution where ILP32 system calls are permitted.
