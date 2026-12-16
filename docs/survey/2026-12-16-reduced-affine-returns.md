# Reduced integer relations and affine call returns (#1900)

The integer kernel already spans every integer relation. Its intermediate
basis can contain large coefficients, and the path producer considers
only four proposals with absolute coefficients at most eight. A separate
rational kernel produced small generators but could lose relations when
reduced modulo a power of two.

Both producers now use the integer kernel. Row Hermite reduction chooses
pivots from the right to keep the free coordinates in input order. Each
later row takes the centered residue at a pivot. Only swaps, negations and
integer multiples of other rows change the basis. These operations are
invertible over the integers. The final sign convention keeps the first
nonzero coefficient positive. The selection limits remain unchanged.

The 200-counter, 512-path example still produces four proposals. On the
trajectory with increments 3, 2 and 1, both analyses now produce the
same saturated basis at 8 and 32 bits. The unit checks its determinant
and separately reduces a negative multiple of 2^130 with a nonzero
remainder.

The hull follows acyclic branching helpers for their writes and return values.
It now also follows calls needed by a scalar transfer. Each call binds
same-type actuals, executes the helper transfers once and copies its
return to the caller before the next invocation reuses those coordinates.
Blocks run in topological order, with simultaneous phis on incoming edges.
Each normal return binds the call result in its own reaching state before
the states are joined. A single block uses the same replay. Cyclic helpers
retain the conservative unknown transfer.
An unsupported result or a mismatched return type gives a free coordinate.
Candidate checks at entry and in the induction step still decide validity.

Against 69b5a0d96, the loop updating a through inc(a), b by two and c
by three went from UNKNOWN to SUCCESSFUL at depth one at both pointer
widths. Returning x + 2 instead of x + 1 kept the counterexample at depth
two. The focused suite ran 59 cases with 49 passes and ten skips.

Follow-up issues: none
