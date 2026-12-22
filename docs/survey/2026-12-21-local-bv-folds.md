# Local bitvector folds

A helper that divides two signed integers can receive zero-extended inputs
from its caller. If the caller checks the result against unsigned division,
the solver may otherwise have to prove two different divider circuits equal.
The same issue occurs with remainder.

## What changes

When both sign bits are known clear, signed division and remainder now
reuse the unsigned terms. This includes a possible zero divisor. The SMT
quotient of zero by zero is all ones and the remainder is zero. Signed
minimum divided by minus one stays outside the nonnegative reduction.
The existing choice fold also applies to signed division and remainder.

Equality against a constant peels addition, subtraction in either order,
XOR and complement by applying their inverses at the original width.
Trailing-zero information survives concatenation, extraction and logical
right shifts. OR and XOR can then concatenate disjoint fields, or split a
constant mask at the boundary of a zero extension.

For i1 the encoder uses Boolean arithmetic and comparisons directly. Signed
true represents minus one. Leading and trailing zero counts fold constants
and visit only bits that can be set. The zero case still returns the original
width, or a fresh unconstrained value if the intrinsic requests poison.
A proof of nonzero allows the encoder to skip that fresh value.

## Measurements

Release builds against 2d7392d81, LLVM 23.1.6 and Bitwuzla. For each input
both binaries ran twice on the same CPU in base, patch, patch, base order.
The means below include the front end. User instructions from perf stat
help separate work done from wall time on a shared machine.

| Input | Base seconds | Patch seconds | Base billion instructions | Patch billion instructions |
| --- | ---: | ---: | ---: | ---: |
| nonnegative_division, new regression, -m64 | 11.218 | 0.207 | 33.445 | 0.233 |
| count_zero_widths | 0.311 | 0.310 | 0.277 | 0.265 |
| count_zero_intrinsics | 0.213 | 0.206 | 0.209 | 0.210 |
| 27_exStbFb | 2.461 | 2.411 | 6.948 | 6.955 |
| kinduction_division_exact_safe | 2.315 | 2.809 | 5.635 | 5.634 |
| kinduction_nested_bounded_early_false | 4.162 | 3.861 | 8.014 | 8.020 |
| array_4 | 6.416 | 6.366 | 19.160 | 19.163 |
| 11_cars | 28.291 | 27.734 | 76.408 | 76.407 |

All eight results matched expectations. The new regression isolates a
large saving when the two expressions become identical. Existing tasks
showed limited changes in instruction counts.
The apparent slowdown on kinduction_division_exact_safe did not repeat
in two more paired rounds run alone (1.834 vs 1.758 seconds, both 5.634
billion instructions).

The 49 SV-Benchmarks unreach-call tasks under c/bitvector* ran with the
YAML data model, incremental BMC, unlimited k steps, step size 2 and a
12-second external measurement cap. Both builds gave 19 correct TRUE
and 14 correct FALSE results. The same 16 tasks hit the cap on both.
Mean instruction ratios on completed cases ranged from 0.979 to 1.003.
This short screen shows no new verdicts.

## Checks

The local_bv_folds test compares folds with native SMT operations at
widths 1, 2, 7, 8, 32 and 65, including zero divisors and signed overflow.
It exhausts i1 arithmetic and ordered predicates, and checks that either
Boolean result is possible for an unchecked poison-producing zero.
The new C regression passed at both -m32 and -m64.

The focused 12-test selection passed. The broader 655-test Vereda
selection had 650 passes and five FUTURE skips. A final selection of the
three new runs and 15 imported tests had 17 passes and one FUTURE skip.

## Exclusions after folding

The Boolean facts test exposed a lost deduction. Rewriting a + 7 != 5
records an exclusion on a. A later equality a + 7 == b + 3 relates the
sums, so intersecting the two sums' bounds alone misses the exclusion.
For equal expressions built from invertible constant operations, narrowing
now maps each recorded exclusion out through one expression and back
through the other at the original bit width. The interval bounds stay
separate because a wrapping operation need not preserve their order.

The original sum case and a mixed subtraction, XOR and complement case
pass in both directions. Bitwuzla confirms the mixed case also retains
an adjacent feasible value.

Follow-up issues: none
