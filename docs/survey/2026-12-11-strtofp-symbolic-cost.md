# Floating conversion model cost and fallback range

The PR model scans the C17 subject sequence before choosing an exact single
IEEE multiplication or division, or a nondeterministic approximation. An
unterminated three-byte input makes later bytes symbolic. Six conversion
branches then encode digit accumulation, exponent scanning, integer
significand normalization, and floating scale construction. The out-of-bounds
read must remain observable even when the conversion result is unused.

## Measurements

The branch was configured and built with LLVM 23, using ten pinned CPUs.
Both nonstring regressions exist. Measurements use unwind 8 and the default
solver, Bitwuzla 0.11.1. Timings are local guides, not a benchmark sweep.

The initial targeted ctest run measured 32-bit mode at 9.294 s wall,
0.385 s walk, 8.741 s solve and 224 MB peak. 64-bit mode took 2.878 s wall,
0.275 s walk, 2.401 s solve and 164 MB. A separate 32-bit run took
9.289 s inside the verifier, including 9.001 s solving. Solver cost dominates.
The initial SMT-only dumps were 451,182 and 519,417 bytes respectively.
Main's supplied comparison binary took 0.064 s and 0.081 s inside the verifier,
with 43 MB peak; its conversion abstraction is substantially less precise.

Three sequential paired runs used the same binary with original and final
model bitcode and no concurrent verifier. Their median wall/walk/solve times
and peak memory were:

| Mode | Model | Wall seconds | Walk seconds | Solve seconds | Peak MB |
| --- | --- | ---: | ---: | ---: | ---: |
| 32-bit | Before | 9.480 | 0.280 | 8.926 | 229 |
| 32-bit | After | 5.373 | 0.281 | 4.948 | 145 |
| 64-bit | Before | 3.148 | 0.339 | 2.615 | 162 |
| 64-bit | After | 2.537 | 0.256 | 2.128 | 117 |

The 32-bit wall ranges were 8.927–9.755 s before and 4.967–5.707 s after;
64-bit ranges were 2.587–3.267 s and 1.967–2.741 s. Local load affected
absolute times, so these numbers are guides. The final SMT-only dumps are
205,390 and 212,605 bytes. Both formulas drop from 56 floating multiplies to
four, with four floating divisions remaining, and from 24 symbolic unsigned
divisions to zero. The remaining floating operations perform the conversions.
An array-based decimal lookup was rejected after 14.015 s and 22.296 s runs;
it saved walking but made symbolic memory selection expensive.

## Equivalent exact computations

Decimal powers now come from constant switch entries. Every reachable entry
is exactly representable in the destination format, just as every intermediate
product was in the old loop. An array lookup was tried but rejected: symbolic
memory selection made solving worse. Binary scales are constructed directly
from binary32, binary64 and x87 encodings, including their smallest subnormals.
The original final cast and single multiplication or division remain.

An integer n fits the significand exactly when its odd part has at most p bits.
For nonzero n this is equivalent to floor(n / 2^p) < (n & -n), with unsigned
negation. This removes the trailing-zero loop; the p = 64 case needs no test.
The parser writes its completed local state to an output argument instead of
using a structure return slot as working memory. This lets scalar replacement
keep parsing counters in SSA form and reduces memory-dependent expressions.

Digit accumulation uses precomputed cutoffs and last digits for bases ten and
sixteen. The old test n > (ULLONG_MAX - digit) / base is exactly equivalent to
n > cutoff || (n == cutoff && digit > last). Decimal multiplication remains
integer multiplication by ten; hexadecimal multiplication is a four-bit shift.
This removes 24 symbolic unsigned divisions from the nonstring formulas.

All reads of the input and writes through endptr remain. Both nonstring
regressions still fail convert.array-bounds-violated.5 at line 18. Internal
loop-unwinding obligations disappear with the eliminated loops; the remaining
parser loops and their bounds are checked as before.

## Fallback precision

For a nonzero decimal subject, digit count plus exponent gives a decimal
order k with 10^k <= magnitude < 10^(k+1). For hexadecimal, exponent plus
four times (digits - 1) gives a lower binary order, with an upper order four
bits higher. These outward bounds constrain the approximation to be normal,
nonzero, or finite when that property is guaranteed. The decimal lower orders
that guarantee a nonzero representable magnitude are -44, -323 and -4950 for
the three formats. These are the ceilings of the decimal logarithms of their
smallest subnormal values. They are bounds, not approximate conversions.

Clipping the digit, fractional-exponent or explicit-exponent counters disables
these magnitude deductions: cancellation after clipping cannot justify a
bound. Accumulation itself never wraps, so an all-zero significand remains
signed zero even if an extremely long zero fraction clipped the exponent.
NaN, infinity spellings, sign, end pointers and the exact path are unchanged.

On the approximate path, infinity sets ERANGE. Subnormal or zero results may
set it; a normal result preserves errno, apart from glibc range endpoints:
a tiny input can round up to the smallest normal and still report underflow.
For example, glibc returns DBL_MIN with ERANGE for
"2.2250738585072012e-308". The model retains this possibility when the subject
bounds do not prove normality. A new failing regression prevents incorrectly
proving that this case is impossible. Directed overflow can return the largest
finite value with ERANGE instead of infinity. Another failing regression
covers this case with FE_DOWNWARD; the fallback keeps this endpoint possible
outside the provably finite range in a directed rounding mode.

The new safe regression covers positive and negative pi with extra digits,
positive and negative 1e30, preservation of zero and nonzero incoming errno,
and nonzero subnormal conversions in all three formats. Its companion failing
regression incorrectly requires ERANGE for ordinary normal inputs. Both run
in 32-bit and 64-bit modes under the reach_error property, with a defined
reach_error function and no undefined native stubs.

## Validation and limits

The baseline targeted run passed 46 registrations against their expectations;
the final targeted run passed 54, including eight new registrations. Every
original verdict is unchanged. The imported strtod test requiring tight
fallback rounding remains a recorded FUTURE skip. The new safe test fails
with the original model and passes with the revised model in both modes.
All three new failing tests fail in both versions. The complete requested odd and
even vereda ctest runs passed 2,100 and 2,099 registrations respectively,
with five existing skips total and no failures.

All four new C files compiled with system clang 21 and ASan plus UBSan in
both modes. The 64-bit safe executable exits normally and all three failing
executables abort, with no sanitizer diagnostics. Leak detection was disabled
because process inspection is unavailable in this environment. The LLVM 23
installation lacks i386 sanitizer libraries; system clang 21 supplies them,
but both sanitized and plain 32-bit executables are killed by SIGSYS before
native validation can finish. Native 32-bit agreement therefore remains
unverified; verifier checks in that mode all pass.

The fallback remains an overapproximation of rounding, particularly in the
decades containing the normal and overflow boundaries and when counters clip.
It does not promise a particular rounded value there. Eliminating all such
boundary false alarms needs a tighter conversion mechanism, rather than
changing the exact operation or choosing an arbitrary rounded value.
