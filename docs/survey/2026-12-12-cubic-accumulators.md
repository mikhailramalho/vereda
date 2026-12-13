# Cubic accumulators in nested loops (#1076)

With an unwind bound of two, main reports an unwinding assertion for
`for (i = 0; i < n; ++i) for (j = 0; j < i; ++j) s += j;`.
The inner loop adds C(i,2), so the final sum is s₀ + C(n,3).
There were two obstacles. ScalarEvolution expanded the inner exit into
a division by two, hiding the polynomial from the outer loop. Even when
the quadratic delta was already visible, the matcher and the walker
stopped one degree short.

## Composing the inner exit

Before asking ScalarEvolution for the enclosing scope, rewrite a direct
inner quadratic recurrence x + y·t + z·C(t,2) at its exact backedge count t.
For a w-bit result, convert that unsigned count to w+1 bits first. Require
ScalarEvolution to express the converted value as an affine recurrence
a + b·k in the enclosing loop. This order matters. A wrapping narrow count
can cease to be affine when zero extended. Extending the coefficients
separately would miss the wrap.

The forward differences of C(a + b·k,2) give

    C(a,2) + (a·b + C(b,2))·k + b²·C(k,2).

This identity holds for negative steps too. Computing x·(x−1) modulo
2^(w+1) and dividing the even residue by two gives C(x,2) modulo 2^w.
Thus only one extra bit of a and b is needed. When the proof fails,
leave the expression to the existing scope evaluation.

## Integrating the outer delta

At the existing fixed point, require all coefficients of the delta
to be loop invariant after substituting proven header recurrences.
Prepending the initial value integrates the delta since the sum of
C(k,r) for 0 ≤ k < n is C(n,r+1). This preserves the existing checks
for cycles and side effects. No new no-wrap flag is needed.

The walker already computes C(n,2) using the extra bit. Multiply it by
n−2 and by the modular inverse of three to get C(n,3) modulo 2^w.
Three is odd, so the inverse exists at every width. The formula gives
zero for n = 0, 1 and 2 even when the subtraction wraps. Ordinary
unsigned division by three after multiplication could lose high bits.

## Checks

The six safe and false pairs exercise a coupled quadratic delta, a
triangular sum wrapping at 32 bits, an 8-bit accumulator with a wider
index, a non-unit stride with a nonzero start, a symbolic decreasing
count and a 16-bit count that wraps. At both data models the first five
pairs go from an unwinding assertion at bound two to the expected proof
or source assertion failure. The last pair retains its answers at bound
13. A wrong extension across the count wrap would change the sum.

Against main, all 77 runs of the 45 existing count-summary files retained
their verdicts and unwinding status. ASan and UBSan agreed with all new
tests on x86-64 and on i386 under emulation. The sandbox rejected direct
i386 execution.

Follow-up issues: higher-degree recurrences and bitwise deltas (#1075).
