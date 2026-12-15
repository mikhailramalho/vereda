# Relational witnesses for bounded callee cells

Issue #1830 follows #1788 and contributes to #1176. On
`kinduction_callee_slot_safe`, the main binary proves safety by
induction at bound one, but exports only `u` in [0,100] and `w` in [0,101].
Those intervals are true at the loop keyword. They discard the correlation
created when a callee assigns `w = u + 1` through stable pointer globals.
The initial state is `u = 1, w = 0`, so exporting `w = u + 1` alone would
be incorrect.

## Checked difference disjunctions

Extend the existing source-visible header observations with pairwise
unsigned differences. Each operand is zero-extended from its own IR width
to the larger width before subtraction. This includes mixed-width scalar
globals, header phis and immutable inputs already supported by the source
namer. A difference is evaluated from operands read at the same arrival,
under that arrival's facts and memory context. The explicit unwinding cut
is included, as for the existing unary observations.

Keep the union of the separate observed ranges rather than their convex
hull. An unknown observation contributes the full domain and prevents
proposing a useful relation. These observations are conjectures only;
neither a constant difference nor a disjunction is assumed by the base
walk. The existing fresh induction replay checks entry before assuming
the conjunction, then checks preservation after havoc. Refutation removes
a proposal and rechecks all call paths with the surviving conjunction.
Only candidates with both obligations discharged and a reachable base
arrival can be exported. No program check is removed or weakened.

The candidate representation explicitly distinguishes zero-extension from
the existing equal-width modular sums. The concrete-value refutation and
retained-base violation evaluators use the same extension semantics.
Cross-loop modular substitution rejects these extended sums, because
zero-extension is not a homomorphism between the two modular rings.

The C renderer resolves each operand at its own debug width and requires
all its source bits to be retained. It first casts to that width's unsigned
type, including for a signed source variable, and then to unsigned long
long. Arithmetic and final narrowing reproduce the candidate's wrapping
sum without signed overflow or integer-promotion surprises. Partial source
observations cannot justify a bound on a zero-extended value.

On the named task, the additional checked predicate is
`(unsigned short)(w - (unsigned short)u)` in {65535, 1}. This retains the
initial state and every backedge state, and excludes `(u=0,w=0)` and
`(u=0,w=100)`, both admitted by the old witness. It is stronger than the
independent intervals, while deliberately not claiming to characterize
every reachable state: the difference 65535 also admits some other pairs.
The new offset-three fixture exercises {65535, 3} with the same mechanism.

## Validation

The witness harness compiles the emitted C expressions at both data models,
checks the initial state and every allowed nondeterministic update, and
requires rejection of the two independent-range counterexamples. It fails
against the main binary. The renderer truth-table test additionally
checks zero-extension of signed and unsigned operands through 8-to-16,
16-to-32 and 32-to-64 bit sums, including all-one bit patterns.

The safe fixture and its FAILED twin use only verifier builtins and the
unreach-call property. Sanitized native harnesses enumerate inputs 0 through
100 through the actual program loop. LP64 returns normally for the safe
fixture and reaches the error stub for the twin. The witness expression
harness uses ASan and UBSan and skips ILP32 sanitizer execution when the
compiler lacks the runtime.

The main binary and the changed binary agree on 24 relevant tasks
(12 C files at both data models), using each fixture's own RUN flags:
10 SUCCESSFUL, eight FAILED and six UNKNOWN. There are no verdict changes.
ESBMC independently validates the stronger witnesses for both safe fixtures
at both widths: all four runs are SUCCESSFUL with all three properties
passed, including the invariant base and inductive-step obligations. The
two CTest halves and resumed batches cover 6,505 distinct tests: 6,280
passed, 225 skipped and none failed after isolated reruns. The existing
FUTURE accumulator variants remain timed out at the normal regression
limit. There were no performance experiments.

Review validation keeps the pointer-set renderer intact and the per-operand
retained-width helper separate. The conditional-candidate mutation anchor
tracks the integer-width guard and still removes only loop invariance. All
20 CI mutations are caught, with none unnoticed or invalid. Focused source
renderer, candidate applicability and callee-witness checks pass.

Follow-up issues: #1918.
