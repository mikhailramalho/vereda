# Skip shapes already folded by the term builder

Recorded 2026-12-03. Related issue: #716.

The term builder rewrites unsigned division and remainder by powers of two, and
bitwise and with a low-bit mask, before range analysis sees the expression.
`Terms::shape` no longer handles those unreachable forms. It still handles
non-power-of-two divisors and non-low-bit masks, where the shape can provide
useful bounds.

`Terms::shapes` already limits operand walks to cases with a constant divisor
or mask, so it needed no change. The out-of-width shift cases in `zeros` and
`srange` were removed earlier; their remaining shift rules still handle
in-range amounts.

This is a cleanup, with no new performance claim. The existing
`constant_chains_powers` test continues to check the constructor folds and
prove them equivalent to the original operations.
