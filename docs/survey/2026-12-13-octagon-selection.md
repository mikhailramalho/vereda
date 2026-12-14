# Octagon selection and stack cells (#1783, PR #1795)

## Why select these candidates?

The domain can propose quadratic numbers of pairwise bounds. Each
admitted proposal adds base and transition obligations. The choices
below trade proof coverage for fewer obligations. They cannot turn a
sample into an assumption. A skipped helper may cost a proof if another
candidate fails induction.

* `strengthenStep` asks whether the proposed family excludes an actual
  model of the failing step. If all claims hold there, adding them as
  hypotheses leaves that countermodel feasible. Keep the family when
  inputs are missing. Select as a group because a supporting claim need
  not exclude the model on its own to help another claim survive.
* If queued claims already block the point, `represented` looks for a
  missing unary coordinate. For a fixed SSA input s, x-s is a translation
  of x at that step. Reversing sign also preserves a range coordinate.
  A second changing cell or header phi adds a dimension. Ranges and
  remainders discriminate different sets, so they get separate tests.
  Remainders require coefficient +1 because unsigned remainder need
  not commute with negation across wrap. This test compares coordinates,
  not the strength of bounds on them.
* The driver's `covers` distinguishes a queued equation from an established
  one. For example, a transition adding two to x and four to y breaks
  x=y but preserves equal parity. An odd coefficient is invertible
  modulo 2^w, so an equation can constrain all bits where its remainder
  constrains only some. Keep the weaker obligation independently. An
  even scaling can itself encode just the low bits. It still goes
  through the implication check. For a blocked step, a refuting residue
  directly implied by one queued equation can therefore justify retrying.
* `preferExistingBasis` substitutes known ranges into an equation to
  check whether a projected unary range adds information. Its binary
  test instead favors a sparse basis. When the same equation has an
  odd total coefficient for each changing operand, either operand is
  determined given the others. Projecting every pair can repeat that
  dependency quadratically. A bound on a pair can still be stronger,
  so this is a selection rule and does not establish implication.
* A global initialized and updated only from literals, selects, phis
  and its own loads already has a finite unary domain that can retain
  holes. Carrying each such cell across every join as an independent
  relational coordinate forms pairs even between unrelated controls.
  A needed load still contributes its joined literal facts to arithmetic.
  This can miss correlations between the cells themselves.
* An enclosing phi is fixed during one inner traversal but can change
  at the next outer iteration. The abstract state can relate it to an
  inner variable through an earlier copy even without a direct inner
  use. Scanning inner operands alone then leaves the model incomplete.
  Sample only existing bindings in the active frame. No reevaluation,
  new symbols or extra solver calls are needed.

## End-to-end stack cell

The `kinduction_octagon_alloca` twins take the address of x as uintptr_t.
That blocks promotion. InstCombine removes the dead conversion later.
Both tests check the prepared alloca and load, then the walker run's
`%x urem 3 in [1,2)` claim. The walker checks the slot's type, frame and
dominance and reads the arrival's memory. The optional assertion can
be skipped on earlier iterations, so the step needs the residue even
when earlier assertions provide no information.

On both ILP32 and LP64, 522ab395e retained the slot but emitted no such
claim and gave UNKNOWN through bound three. With a1f4aa484 the safe
case proves at one. Both versions fail the extra x != 28 check at
three. Choosing nine and checking every iteration visits 1, 10, 19,
28. Native Clang 21 address and undefined behavior sanitizer runs on
both ABIs returned zero for the safe case and aborted at the assertion
for its twin. All 166 focused tests passed, including the four new runs.

## Producer removal

The [overlap and ablation study](2026-12-13-wrapped-octagons.md)
measured 183 of 501 useful facts. Only these two producers had nonempty
useful output fully covered in that replay.

| Producer | Useful covered | All covered | Loss on removal |
|---|---:|---:|---|
| Scalar remainders | 12/12 | 26/37 | Guarded odd stride after wrap |
| Scalar strides | 3/3 | 15/24 | Eight signed-wrap proofs |

No producer with observed output had all its proposals covered. Absence
of useful output gives no evidence of redundancy. Neither producer above
can be removed without losing proofs. The guarded-wrap control was added
after the ablation scan, so its loss is separate from the scan counts.
Keep all producers and remove duplicate claims individually.

Follow-up issues: #1783.
