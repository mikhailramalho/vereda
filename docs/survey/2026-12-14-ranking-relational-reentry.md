# Relational entry invariants and select filtering (#1714)

## Result and scope

The select transfer now uses the existing audited comparison refinement on
its operands. This is an exact extension of the sign proof, not a relational
invariant engine. General relational entry proofs require a new mechanism;
this entry records its obligations and an implementation design. In
particular, the decrement, modular doubling and xor re-entry controls remain
UNKNOWN. They are not treated as solved by the select change.

The issue names review probes t_decrement, t_wrap_dbl and t_xor, but their
source files are absent from the repository. The new
ranking_relational_reentry_{safe,false} controls reconstruct those patterns;
they are not claimed to be the original review probes. Both data models are
covered. The decrement uses an independently chosen lower bound: the safe
case has floor in {1,2}, initially step = floor + 1, and replaces step by
step - 1 only when step > floor. The twin admits floor = 0. Doubling starts
at the high unsigned bit and resets a wrapped zero to one; its twin retains
zero. Xor alternates 2 and 1 using xor 3; xor 2 instead reaches zero.
Unsigned arithmetic and a saturating inner subtraction avoid C overflow.
Each twin has a reachable nonterminating inner execution.

## What signs can prove

EntrySigns computes signs over all dynamic executions of each integer SSA
value. Its least fixed point includes preheader, backedge and enclosing-loop
updates. Each transfer is monotone in its input masks. The branch filter
intersects a tested value with the sign projection of an exact bit-vector
comparison region. A select admits precisely the true operand under its
condition and the false operand under its negation, so the same filter is
sound at those two uses without a dominance test.

The helper accepts only a comparison between that very operand and a
literal, handles swapped predicates, and retains the existing dependency
audit. A comparison with a different SSA value contributes no refinement.
There is no inference about another load, memory contents or a producer
with an unsupported dependency. Narrowing and modular arithmetic retain
their existing transfers; nowrap annotations supply no premise. The union
of the two filtered masks is still an overapproximation and still monotone.
The ranking descent check and the audit of every loop remain unchanged.

The direct SSA regression in weighted_ranking constructs an enclosing-loop
phi receiving a select over a fresh byte extended to 32 or 64 bits. Replacing
zero by one makes the step strictly positive at every inner entry. The
zero-reset twin permits stutter and must fail to produce a rank. Linking
this new regression against the original ranking implementation fails its
positive assertion; linking against the new implementation passes all eight
checks, including the inverse predicate with the literal on the left and
the tested value in the true operand. This isolates the select transfer from compiler optimizations.

The C select controls already pass on main: the branch/phi representation
or SCEV can establish their bounds. They remain useful controls, but are not
reported as newly gained answers. In an earlier deterministic reset probe,
LLVM hoisted a comparison through a phi into a separate Boolean phi. The
relationship between those two phis cannot be recovered by filtering only
users of the original scalar. Recognizing a source ternary alone would
therefore leave an equivalent SSA representation unsupported.

## Why a relational proof is separate

For decrement, a sign class does not retain step >= floor. Subtracting one
from the positive class includes zero even when a correlated condition
would exclude it. For xor, the positive class includes 3, so xor 3 can
produce zero although the reachable set is only {1,2}. For doubling, modular
wrap, the zero test and its rewritten Boolean recurrence must be related.
The current scalar transition deliberately gives enclosing-loop inputs
fresh arbitrary values. A prefix proof applies only to its supported flat
function shape; the first outer iteration cannot stand for later entries.

The interval and octagon analyses already produce useful relational and
finite-union candidates. Their API explicitly calls these claims rather
than facts. Their validity comes from separate initiation and preservation
checks in the safety induction driver. Ranking has neither that checked
candidate evidence nor a mapping from those proof snapshots to its fresh
bindings. Conjoining those proposals directly would make a false premise
prove termination. Running the target transition alone would also miss a
reset in an enclosing latch or an intervening loop.

## Design for an exact entry proof

Use a finite system of program-point predicates on the total integer proof
copy. Define a snapshot at every relevant block entry and loop cutpoint.
Predicates refer to values available together at that point, not arbitrary
SSA definitions from different dynamic executions. Map phi inputs
simultaneously on each predecessor edge. Preserve branch conditions,
select conditions and all original integer widths. Unsupported producers
become unrestricted roots; an unaudited dependency cannot justify a guard.
Memory needs its own proof mechanism and is outside this scalar design.

Reuse the interval, octagon and finite-union proposals as claims. Include
comparison predicates and finite value sets needed by the controls: step
>= floor with floor >= 1, step != 0 after reset, and step in {1,2} for xor.
The actual proof uses unsigned/signed comparisons explicitly; a wrapped
subtraction is not mathematical order. Affine range proposals that cannot
express an ordered relation without wrapping must not be reinterpreted as
that relation. Boolean phis and their defining comparisons participate in
the same snapshot, so hoisting a test does not destroy its meaning.

Prove initiation from arbitrary function arguments on every entry edge.
Prove preservation on every CFG edge under the predecessor's candidate
conjunction, including all outer backedges, bypasses and loop exits. A
finite Houdini elimination can discard every claim refuted by either
obligation and recheck dependents after each deletion. Solver UNKNOWN,
unavailable models or an unsupported transfer establish nothing. Accept
only the surviving, fully discharged simultaneous inductive system. No
ranking or assumed termination is needed for this safety invariant proof.
Circular support is legitimate only within this globally initiated and
preserved system, never from unchecked candidate lists.

A block-level system avoids treating a truncated inner loop as its exit.
If implemented instead with walker loop summaries, every possible finite
exit must be covered and the invariant obligations at all summarized
headers must be discharged together. An inner rank may then consume only
checked facts instantiated in its own pre-state bindings. The evidence
must identify the proof copy, program point, value map and predicates; it
must be invalidated when the IR changes. Existing callee handling must
continue to use arbitrary inputs until call-context facts have their own
proof. Every child loop still needs an independent termination argument.

Implementing and validating this evidence boundary, the simultaneous CFG
obligations and the snapshot translation is substantially larger than the
local select change. It should be reviewed as a separate mechanism rather
than hidden inside EntrySigns. Essential negative controls include an
outer latch setting zero, a guard Boolean surviving a changed scalar,
simultaneous phi swaps, a conditional predecessor, modular truncation, and
an unsupported producer. None may gain a termination proof by importing a
first-entry or unproved candidate fact.

## Validation

A comparison of 58 relevant configurations against the supplied main
binary gives identical verdicts: 24 SUCCESSFUL, 2 FAILED, 32 UNKNOWN.
This includes both widths of all new controls and existing entry guard and
support tests. No answer is lost or changed. The safety pair uses the
unreach-call property and a defined reach_error body. The terminating
select family passes, while the nonterminating select and relational
families remain recorded KNOWNBUGs with their intended verdicts preserved.
The knownbug markings do not claim a FAILED nontermination certificate.

All six new C files were compiled with Clang and ASan+UBSan for both data
models. Native 64-bit controls gave eight successful exits, one expected
abort, and seven bounded observations of nontermination without sanitizer
diagnostics. The native nondeterministic byte stub returns zero, exposing
the bad decrement and zero-reset executions. These observations validate
those executions; the proofs of termination are the verifier obligations.
Leak detection was disabled because the sandbox prevents its thread scan;
address and undefined-behavior checks remained enabled. All sixteen native
32-bit executions were killed by SIGSYS before running the test. Native
32-bit sanitizer validation therefore remains unverified; emulation is not
reported as native execution.

The two requested ctest halves and their exact results are recorded in
REPORT.md, together with any environmental failures or incomplete checks.
No performance experiments were performed.

Follow-up issues: relational entry invariant certification and snapshot translation for #1714; nontermination certificates through nested re-entry; native 32-bit sanitizer validation in an environment permitting the i386 syscall ABI.
