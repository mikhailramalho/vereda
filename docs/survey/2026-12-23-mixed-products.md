# Mixed-width promoted integer products

A signed m-bit integer times a nonnegative n-bit integer fits in m+n
signed bits. Use that width for a product of a sign extension and a
value with proven leading zeros. Respect the existing width-preservation
mode used by summaries. In particular this exposes the product width to
a following signed division.

Three alternating local pairs on ccaf8b637 and the patch, Release builds
at 2400 MT/s. With Bitwuzla, assert 50 independent 32-bit equalities
`(sext(x) * zext(y)) /s sext(z) == 73` on fresh symbolic bytes.
Median construction through solve fell from 478 to 234 ms and median
peak RSS from 162,288 to 109,000 KiB. For 500 independent equalities
without division the medians were 668 and 655 ms. A bound already
proved without the solver, product at most 32767, rose from 6.17 to
7.96 ms across 500 checks. All probes are synthetic.

Direct equivalence checks compare both operand orders with native
bit-vector multiplication including a width at which no narrowing is
possible. Focused CTest had 454 passes and 19 skips after building and
rerunning three missing direct tests.

Follow-up issues: none.
