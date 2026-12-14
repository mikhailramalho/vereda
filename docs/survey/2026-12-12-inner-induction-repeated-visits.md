# Repeated visits in inner induction (#1077, review of #1704)

The retry at depth k checks the first k inner visits and then a visit
after k back-edge hypotheses. Repeating this construction for the outer
prefix and step duplicated the same subproblem on every outer iteration
of the reset examples. At k = 31 the ILP32 reset retry went from 4,158
symbols to 66. Neither the requested bounds nor the induction depth changed.

## When a visit can be repeated

For unreach-call the walker checks that the loop header has no phis and
that the loop and its transitive callees do not read, write or allocate
memory. The audit admits fresh scalar inputs and the property call,
rejects unknown effects and excludes threads. It applies to nested loops,
including nesting across calls.

Every SSA value from outside the loop then has the same value on every
visit. All other values are recomputed. An execution that reaches an error
or an exit on a later visit can make the same choices on the first visit.
Deleting the preceding visits preserves the exit values and memory, and
each retained visit is a real execution. In particular, a path that breaks
or returns can still carry its result to a check after the loop. The base
walk retains an unwinding obligation on the back edge. In the step, one
checked visit from the actual arrivals covers the body and suffix. An
abstracted inner loop with this property needs only the original checked
transition. This also handles the extra loop formed by the continue path in
the review probes.

## Refuting a step in parts

Two smaller queries can reject a step. Neither supplies a proof or a
program counterexample.

* In the ordinary step, if a fresh input at an inner header can choose
  the exit directly, restrict the assumed outer visits to that exit.
  The branch guard stays on the exit. The checked outer visit retains
  its full inner unrolling. A violating execution under these extra
  restrictions also violates the unrestricted step.
* In a register-only nest with outer state, try the first arbitrary
  outer visit of the retry. The enclosing visit assumes its own checks,
  but the inner transition still checks its prefix and final visit.
  These obligations are part of the full query. They do not depend on
  the separate outer prefix or on later outer visits.

Only an ordinary property violation can refute the step this way.
An unwinding failure, a candidate failure, an inconclusive solver answer
or a safe fragment requires rebuilding the complete step. Candidate
initiation, preservation and removal still belong to the complete check.
A satisfiable fragment cannot skip a proof of the same obligations, and a
successful induction still requires the reachable base case.

## Review sample

At both widths all 17 false programs gave FAILED within 120 seconds.
The break and after-exit cases recovered from timeouts and the continue
case gave FAILED where both prior binaries timed out. All 14 previously
proved safe twins still proved at both widths, including the wrapping
counter. The supplied main times round the carry and triangular examples
to zero seconds. Using fresh unrounded main measurements for these four
runs and the supplied positive times elsewhere, every failed case was
within twice main's time.

The original abstract-inner rerun program now has a separate test for the
bound-one proof by inner hypotheses. The modified test still checks the
driver's obligation to revisit an inconclusive step.

Follow-up issues: reuse inner transitions across bounds for loops that carry memory state and handle repeated outer callee activations that survive call expansion.
