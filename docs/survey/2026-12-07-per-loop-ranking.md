# Per-loop linear ranking proofs (#40, second step)

#1042 tried a linear ranking only for an entry function whose single loop
was unnested, so two sequential loops, or an inner loop under a SCEV-bounded
outer one, stayed UNKNOWN.

`analysis::Prover::visit` now accepts a client proof for each loop that SCEV
and the object-walk proof leave unbounded. The driver supplies
`walker::ranking` with a fresh solver, encoder and memory for every loop, on
the original IR after the reachable-program audit; analysis still includes
no walker or solver code. Every other loop and call must still pass the
audit before TRUE.

`ranking` audits the loop body for #1042's total integer subset (integer
SSA, `__VERIFIER_nondet_*` and `__VERIFIER_assume`, no pointer arguments).
Its transition comes from one of two walks:

- If the loop is its function's only loop and the whole function is in that
  subset, the walk starts at the function entry, as in #1042, so facts the
  prefix establishes (`y >= 1`, `a == b`) support the rank. Every entry to
  the function starts from arbitrary integer arguments, so those facts hold
  on each entry to the loop.
- Otherwise `scalarLoopTransition` starts at the header from fresh phis and
  fresh values for everything defined outside the loop, keeping only total
  SSA identities among them. A rank it proves holds on every entry, including
  re-entries after an outer loop changes the bound.

Candidates and the acceptance query are #1042's: UNSAT of
`next && !strict_descent` over header phis, their negatives, sums and
differences, widened by two bits. No signed-overflow freedom is assumed.

A loop with inner loops is refused: the transition walk cuts inner loops
short, so it does not give their full effect. Such a loop can still pass
SCEV or the object proof.

The first version used only the prefix-free walk. It lost five TRUE tasks
that need prefix facts (termination-crafted Bangalore-2 and Stockholm-1,
AliasDarteFeautrierGonnord-SAS2010-speedpldi4, termination-restricted-15
b.03 and b.09), which is why the prefix walk is kept where it is sound.

New tests at `-m32` and `-m64`: sequential loops, an inner rank under a
SCEV outer bound and an inner bound changed on re-entry become TRUE (UNKNOWN
on main and #1042); their false counterparts and the refused outer rank stay
UNKNOWN. On the 1,604 expected-true and 30 sampled expected-false
termination tasks (2 s), verdicts match #1042 exactly (1,215 TRUE) with equal
CPU, and no expected-false task answers TRUE.

Not handled: supporting invariants proved at every loop entry, outer ranks
composed with inner-loop effects, ranks over memory, and coefficients other
than ±1.

Follow-up issues: #1056, #1057
