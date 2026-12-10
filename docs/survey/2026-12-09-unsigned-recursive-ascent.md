# Increasing unsigned recursive ranks

Part of #1055. The pure recursive-component proof previously required a
common unsigned argument to decrease on every call cycle. It now also tries
its complement, `UMAX - argument`, after all existing descending candidates.

For an increase by a nonzero constant step, a dominating guard must establish
`argument <= UMAX - step`. The typed bitvector addition then cannot wrap,
so the complement strictly decreases. Every edge in the component must use
one common argument position and direction. Unchanged edges still have to
form an acyclic graph. Purity restrictions and arbitrary-argument checks of
remaining loops are unchanged.

Eight 32/64-bit configurations change from UNKNOWN to TRUE: direct and
mutual recursion, a maximum-bound guard and a symbolic upper bound. Two
high-bit-stride configurations were already TRUE, but now have a recursive
rank certificate. Ten wrapping, neutral, mixed-direction and reconvergent
controls remain UNKNOWN. A direct IR test covers a zero-argument component.
Native positive controls pass at both widths, with address/undefined
sanitizers at 64 bits.

Validation: 37 focused cases, 3,730 own tests and 16 active recursive imports
pass. Five existing own tests remain skipped.

Combined ranks, external helpers and memory remain outside this slice and
tracked in #1055. No performance gain is claimed.
