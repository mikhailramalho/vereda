# Checked source congruences before InstCombine (#1818)

The two reach-error parity examples in the #1781 survey lose their unsigned
header phi in the first InstCombine. Main proves the optimised program by
induction but emits empty correctness witnesses. The missing information is a
residue class, which an interval hull cannot reconstruct. This change adds an
independent modular proof before that loss, rather than treating debug names,
observed prefixes or LLVM simplification as invariant evidence. The validator
cost study remains separate; no timings or performance decisions were made.

## Proof and source correspondence

The loader exposes promoted IR immediately before the first InstCombine to an
analysis callback. Only an unreach-call k-induction run that writes a witness enables the
collector. The supported domain is an unsigned integer local, with an exact
full-width debug binding to a loop-header phi, at widths 8, 16, 32 or 64.
Existing source-export checks reject shadowing, unavailable declarations,
ambiguous aliases, expressions, fragments, volatile and atomic types, inlining,
and variables declared inside the for initializer.

For each phi, every outside incoming value must be a defined constant. Every
inside incoming value must be the phi itself, its addition with a constant in
either operand order, or its subtraction of a constant. Unknown updates, missing initialization,
undef, poison, signed variables and unsupported types give no record. Every
incoming edge participates; the analysis does not select a convenient latch.

Let w be the original bit width and r the first entry value. Choose k from the
minimum trailing-zero count of all increments and all differences between entry
values and r, capped at w-1. If k is zero, export nothing. Otherwise M = 2^k
divides 2^w, every entry has residue r modulo M, and every backedge adds a
multiple of M. Consequently the predicate is inductive in the complete modular
state space, including overflow. The cap keeps the modulus representable at the
original width. A final explicit entry-residue check must also
pass. No solver timeout, heuristic switch or unchecked assumption is involved.
This proves the syntactically supported transitions exactly; general guarded
updates remain outside this domain.

Source translation happens while the complete debug binding and original width
still exist. Arithmetic in the emitted C expression is unsigned and narrowed to
the original width, so integer promotions introduce no signed overflow. The
record contains the finished expression, source location and a deletion-aware
weak handle to the basic block. It contains no erased scalar or recurrence.
The weak handle does not follow replacement. Export requires the very same
surviving block to remain a natural-loop header, the source keyword to remain
unambiguous in its function, and a feasible retained base visit. Location equality
alone never matches a record. Deleted blocks, changed headers and unsupported
mapping transformations safely lose the annotation.

Records are only appended after the ordinary whole-program induction proof
succeeds. They never enter candidate lists, solver hypotheses, bounds, loop
summaries or property checks. A failed or inconclusive ordinary proof cannot
produce a correctness witness using this mechanism. Surviving scalar candidates
continue through their existing checks independently.

This first producer does not normalize compound updates or promotion/truncation
chains, and does not handle variable strides, signed locals or memory cells.
Those cases keep the existing proof and export behavior.

## Regression and comparison

The new safe/failing pair starts at 4294967294 and adds two/one respectively.
Both data models must produce SUCCESSFUL with a parity annotation / FAILED with
a violation sequence. The safe execution wraps to zero; the failing execution
reaches reach_error on its second iteration. Existing witness_kinduction_safe now requires
parity annotations at both data models; kinduction_unreach_safe also runs with
`--witness -`, which enables the collector, next to its plain runs.
The scalar assertion example remains a separate ordinary proof regression.

The proof-level test exercises two outside edges and two backedges, commuted and
zero increments, negative increments in both add and sub IR, reversed-subtraction
rejection, wrapping entry constants, moduli two and
four, all four supported widths, a nonzero 64-bit residue, entry differences
reducing the modulus, incompatible entry residues and odd update rejection,
unknown entry/update rejection, undef/poison, signed-type refusal and weak-handle
invalidation after module deletion.

A fixed comparison of 16 relevant files at both data models (32 tasks) against
main gives identical verdicts: 16 SUCCESSFUL, 14 FAILED and
two UNKNOWN per binary, with no errors, wrong answers or lost answers. The
selection includes both parity examples, their failing twins, scalar induction,
octagonal witnesses, an inconclusive nonlinear loop, lock resets, callee slots,
a nested loop and the new wraparound pair. All expected head-output patterns
also match. No broader task sweep was run.

To reproduce the comparison, use each file's first RUN, replacing its data-model
flag with each of m32 and m64, through the same front end and either
the main binary (7f8bbd88a) or the changed binary. The files under tests/vereda are:
kinduction_scalar_safe, kinduction_scalar_false, kinduction_unreach_safe,
kinduction_unreach_false, witness_kinduction_safe, witness_kinduction_false,
witness_kinduction_unknown, witness_kinduction_octagon,
witness_kinduction_octagon_false, kinduction_lock_reset_safe,
kinduction_lock_reset_false, kinduction_callee_slot_safe,
kinduction_callee_slot_false, kinduction_nested_bounded_safe,
witness_erased_congruence_safe and witness_erased_congruence_fail (all .c).

ESBMC 8.8.0 validates the actual emitted YAML for kinduction_unreach_safe and
witness_kinduction_safe at ILP32 and LP64, with correctness-witness validation,
unreachability-intrinsic checking, standard checks disabled, multi-property
reporting and k-induction through step ten, as in #1781. Main's empty witnesses
leave the reach_error property UNKNOWN in all four runs. With the emitted
congruence, all four reported properties pass: invariant initiation,
preservation and both reach_error checks. Negating each emitted predicate makes
initiation fail and the validator reports FAILED. The validator still warns
about an unwinding cut with unwinding checks disabled. These property-level
observations supplement the independent complete modular proof; the success
banner alone is not evidence of unbounded validity. Validator exit status is
zero even for these FAILED and UNKNOWN reports.

Natively under ASan+UBSan the exported invariants hold; `ctest -L vereda`
passes.

Follow-up issues: #1914.
