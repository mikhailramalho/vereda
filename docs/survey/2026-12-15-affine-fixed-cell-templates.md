# Affine templates over fixed memory cells (#1723)

The finite global-cell producer requires non-singleton scalar ranges for
both operands. It also requires direct, simple accesses to each integer
global, a finite literal vocabulary, and a small common writer. Consequently
it cannot even propose an equality between two unbounded counters, between
escaped scalars, or between fields of a global aggregate.

The smallest useful extension is a second source of templates: explicit
integer comparisons in a flat loop. This source needs neither a unary
bound nor an enumeration of writers. It reuses the affine expansion of
addition, subtraction, constant multiplication and constant shifts. Signed
comparisons and integer equality supply a modular range and its complement.
Header phis, scalar globals and fixed global fields can share an expression.
After constant folding and cancellation, a new relation must have at least
two operands at one integer width; unary thresholds remain with the existing
scalar producers. Widening casts are outside this affine expression domain.
A signed comparison translated into a modular difference is only a proposal:
wrapping can invalidate it, and the comparison at its original program point
does not establish a claim at the loop header.

## Fixed cells and effects

A simple integer load from a constant global address can describe a cell.
The descriptor must be in the selected loop, use address space zero, and
fit completely inside a defined global object. Negative offsets,
one-past loads, overwide loads, variable addresses, volatile accesses and
atomic accesses are excluded. Repeated loads of the same global, byte offset
and integer type share one descriptor. Whole scalar globals retain their
existing representation. The descriptor description includes its integer type
so deduplication cannot merge claims at different widths. The integer width
determines the wrapping sum;
the target data layout determines the address and byte interpretation.

A descriptor is explicitly marked in its candidate. A dominating load
that another producer uses as an SSA input keeps its original meaning.
This distinction is necessary even when the two loads have the same address:
the value captured before the loop can differ from current memory.

At each induction arrival, the consumer reads the descriptor from that
arrival's memory snapshot under its own guard. It does not evaluate the
original load instruction or reuse that instruction's SSA value. The same
snapshot read supplies retained base and transition observations. Calls,
escaped pointers and overlapping byte writes therefore use the ordinary
byte-memory encoding. There is no static assumption that a writer preserves
the cell, and no new effect summary to trust.

Every surviving proposal goes through the existing initiation and
preservation obligations. An unavailable observation cannot refute a claim;
it also cannot establish one. Dropping a claim triggers the ordinary replay.
No reachable failure is inferred from an arbitrary-state induction model.
The existing nested-loop and interprocedural-nest exclusion remains in
force: this change supplies flat-header invariants, not nested exit relations.
No check, refinement requirement or proof obligation is weakened.

Equivalent ordinary claims are normalized by folding constant starts and
sorting terms. An extra copy is omitted only when that claim is still in
every affected step. A claim dropped by one step can be proposed again with
new supporting hypotheses. This preserves the ordinary resume obligations
without forbidding a potentially useful strengthening retry.

The source-invariant exporter currently declines marked cell descriptors.
It must not print the descriptor's SSA temporary as a source variable.
Scalar-global and phi witness export is unchanged.

## Reproduction and regression coverage

Three safe/FAILED pairs use a nondeterministically guarded equality check.
Skipping that check permits arbitrarily long gaps between observations, so
the safety induction hypothesis alone does not supply the missing relation.
The scalar pair uses wrapping recurrences `x = 3*x + 1` and `y = 3*y + 1`.
The escaped pair passes globally stored counter addresses to a callee with
the same updates. The aggregate pair increments two struct fields through
a callee. Each FAILED twin adds a nondeterministic byte write overlapping
the second counter after its ordinary update.

At both ILP32 and LP64, main returns UNKNOWN for all three safe programs
at maximum depth five. The change proposes the equality and proves each
at depth one. Both binaries return FAILED for all three twins at both
widths. In the changed FAILED runs, the equality is proposed, fails
preservation, and is dropped before the reachable counterexample is found.
The tests require the safe runs to report the new equality proposal.

A C++ unit test runs with both pointer data layouts. It checks descriptor
bounds, volatile rejection, canonicalization of repeated field loads,
a nonzero affine offset, and the distinction between a dominating SSA
load and a current-memory descriptor. Pointer comparisons are outside the
integer template domain.

Clang ASan+UBSan cross-checks enumerate all 65,536 bit sequences of up to
16 nondeterministic calls for each program. Native LP64 runs report zero
errors for every safe program, 7,088 errors for the aggregate FAILED twin,
and 7,168 for each other FAILED twin, with no sanitizer diagnostics.
All native ILP32 sanitizer binaries terminate with SIGSYS in this sandbox
before producing a result. The same binaries run under QEMU user mode and
give the same counts without sanitizer diagnostics. This supplementary
execution does not satisfy native ILP32 validation, and the finite enumeration
does not replace the verifier proof.

## Sample and suite

The comparison uses the same sixty ILP32 unreach-call tasks listed in the
December 12 survey: ten Problem05 combinations, eleven false FIFO
combinations and thirty-nine minepump controls. Both binaries use the same
frontend, incremental BMC and k-induction, with an 8 GiB address-space cap,
a sixty-second external deadline including compilation, and at most two
verifier processes. Expected verdicts come from the unreach-call metadata.
The reference binary is main at `7f8bbd88a`.

The first pass gives main 31 SUCCESSFUL, 24 FAILED and five unanswered
runs; the change gives 31 SUCCESSFUL, 25 FAILED and four unanswered runs.
Serial reruns recover main's FAILED answer for label42 with ring 01.
The resulting comparison has 31 SUCCESSFUL, 25 FAILED and four unanswered
runs for each binary. All 56 common answers agree with the metadata; there
is no wrong answer and no lost answer. The unanswered cases are label40
with ring 01, label41 with ring 02, label44 with ring 04, and label48 with
ring 02. No performance conclusion follows from these runs.

The two alternating CTest halves cover 6,513 distinct entries. Continuations
allow the existing 300-second regression timeout to report both accumulator
FUTURE cases as skipped after the initial 295-second commands stop. There
are 6,288 passes and 225 expected skips: 221 FUTURE and four KNOWNBUG entries.
The two existing native-sanitizer harnesses initially fail to reserve ASan
shadow memory under the address-space cap; both pass when native execution
is exempt and their verifier subprocesses remain capped.

Early testing found that unary comparison exclusions bypassed six existing
resume fixtures. Restricting the new producer to relations, and omitting
only equivalent claims retained by every step, restores those fixtures
without changing their expectations. All 25 focused checks pass on the
final binary, including the new tests and both widths of the existing
resume fixtures. The final first-half core recheck passes all 3,144 entries on the frozen
binary.
Transient launch failures during a relink are rerun after linking finishes;
they do not count as final test outcomes.

Follow-up issues: extend unbounded and aggregate templates beyond explicit comparisons; support mixed-width affine expressions; extend descriptors to symbolic addresses and stack or heap aggregates; nested-loop exit relations across guarded and interprocedural exits; export source predicates for aggregate cell descriptors; complete native ILP32 sanitizer validation outside the syscall-restricted sandbox.
