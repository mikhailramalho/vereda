# printf's 64-bit decimal conversion in 32-bit pieces (#1326)

2026-12-10, on top of #1241's branch (perf/1241, 9e9c0708), whose written-out
digit steps this changes. Measured on cores 32 and 33 of the shared main
machine, base and new side by side, so the ratios matter more than the
seconds.

## What the solver gets

The SMT dump of `snprintf(b, 32, "%ld", nondet)` holds 20 `bvudiv` of the
value by 10^k, all 64 bits wide (the term builder folds the chain
`(x / 10) / 10` into `x / 100`), and 20 64-bit `bvurem` of those by 10.
The digit count tested each quotient against zero, so even the length of
the text went through the dividers. Bitwuzla abstracts multiplication and
division of 33 bits or more and refines them lazily. A property that needs
the digits themselves, as an asserted `strlen` does, is slow; one that needs
only the length is fast, which suggests the refinement of twenty 64-bit
divisions is the cost (not profiled inside Bitwuzla).

## The change

In `models/printf.c`, a 64-bit value in decimal is cut into three pieces
below 10^9: `hi = u / 10^9`, `top = u / 10^18`, `mid = hi - top * 10^9`,
`lo = u - hi * 10^9`. The digit steps then run over `lo`, `mid` and `top`
with 32-bit arithmetic, so two 64-bit divisions remain. The digit count is
now `u >= base^k` for each step, for every base and width, so the length
needs no division at all. The text is the same: the differential harness of
#1241 (every conversion, length, flag set, width, precision and capacity
form against glibc, values at each power of two and ten and their
neighbours) gives 16,059,659 calls and no difference at 64 bits under ASan
and UBSan, and the same at 32 bits under trapping UBSan.

The two halves were measured apart. The comparisons alone took one `%ld`
from 9.1 to 6.0 s and three in a loop from 87 to 70 s. The pieces did the
rest, but alone they made a length-only query slower (the new test below:
0.16 s before, 1.2 s with the pieces, 0.25 s with both), since 32-bit
divisions are bit-blasted outright where the 64-bit ones were abstracted and
never refined. Computing `top` as `(hi >> 9) / 5^9`, a 32-bit division,
gained nothing measurable and was dropped.

## Numbers

| probe | before | after |
|---|---|---|
| `"%ld"` of a nondet long, `strlen` asserted, once | 4.9 s, 188 MB | 1.9 s, 104 MB |
| the same, twice in a loop | 43.1 s, 374 MB | 12.7 s, 169 MB |
| the same, three times | 71.9 s, 435 MB | 17.8 s, 197 MB |
| `"%ld:%x"` three times, lengths asserted | 201 s, 550 MB | 71.8 s, 321 MB |
| `"%lld"`, length and sign asserted | 3.49 s, 238 MB | 0.52 s, 89 MB |
| #1241's `"%ld:%5d:%x"` three times | over 300 s | over 300 s |

Verdicts and bounds are unchanged. The last probe still does not finish,
and neither does `"%d:%5d:%x"` three times, which has no 64-bit conversion
at all: what remains there is the 32-bit conversions and the width's
padding loop at bound 4 (#1325), not the chain this issue is about.

## The encoder

Division by a constant is not treated specially beyond folds: `(x / c1) /
c2` becomes `x / (c1 * c2)`, a power of two becomes a shift, and only a
symbolic divisor narrows to the operands' known width. The 2026-12-01
survey tried a pinned quotient and remainder and a reciprocal multiply in
the term builder, and Bitwuzla's own divider beat both. Splitting a value
by its decimal pieces is a fact about printing numbers, not about division,
so the model is the place for it.

## Tests

`printf_decimal_64.c` (the length is that of the value and ends in a
digit, -m64 and -m32) and `printf_decimal_64_false.c` (10^18 + 10^9 is
written whole, so its text is reachable). Both agree natively under ASan
and UBSan, at 64 and 32 bits, with edge values at every power of ten.
The Vereda suite, these included, passes: 3,687 runs, 5 skipped as known
bugs.

Follow-up issues: the remaining cost of `"%ld:%5d:%x"` three times is in
the 32-bit conversions and the padding loop (#1325); not measured further
here.
