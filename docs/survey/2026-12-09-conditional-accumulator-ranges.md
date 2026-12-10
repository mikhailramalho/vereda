# Conditional accumulator ranges

In `loop-invgen/half_2.i`, the affine relation between an increasing counter
and a decreasing accumulator also admits signed modular aliases. The base
version remains UNKNOWN through bound 4.

On the existing inconclusive-step retry, loops with a decreasing affine
accumulator and a signed increasing-counter exit propose two checked ranges:
the distance from the accumulator's initial value is nonnegative, and the
counter's overshoot is bounded when its initial value is at most the limit.
The latter is an implication, so negative inputs and zero-trip executions
remain possible. Every proposal still needs entry and preservation checks;
wrapping refutes unsuitable ranges.

The default solver now proves `half_2.i` at bound 1. The unsigned `vnew1.c`
loop gets no new candidates and retains its previous UNKNOWN verdict and
candidate sequence. This does not address its division-abstraction gap
(#1271), and makes no performance claim.

Candidate identity includes both the guard and modulus. Availability checks
reject mutable or unavailable guards. Guarded claims are omitted from source
witness invariants until implication export is supported; they are never
exported as an unguarded range. Follow-up issue: #1278.

Validation: the own suite has 3,710 passes and five existing skips; all 12
active imported induction tests pass. Eight new CLI configurations cover both
widths, negative inputs, zero trips, actual assertion failures and wrapping.
The candidate/checkpoint units pass, and 36 native cases give their expected
outcomes. The false and zero-trip controls retain their baseline verdicts;
the wrapping counterexample remains UNKNOWN and its unsuitable range is
rejected. No all-corpus improvement is claimed.
