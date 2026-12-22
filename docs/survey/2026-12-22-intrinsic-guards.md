# Floating truth tests and intrinsic guards

Compared release builds of d6bb3f0c3 and the encoder changes on LLVM
23.1.6. The probe expands fp_truth_symbolic.ll to 256 distinct nondet
double calls, each immediately passed to __VERIFIER_assume. It checks
the first input with the same unordered-or-not-equal comparison to zero.
Five alternating pairs all returned SUCCESSFUL.

| Mode | Median verifier time | SMT bytes from set-logic through exit |
|---|---:|---:|
| Native | 26 → 17 ms | 51255 → 50683 |
| --fp2bv | 38 → 21 ms | 180493 → 68553 |

The native test uses isZero. In the bit-vector encoding either zero has
all magnitude bits clear. This includes the explicit integer bit for x87.
NaNs remain true. The negative test demonstrates that a floating assumption
admits NaN.

Min and max share operand selection across intrinsic calls and atomic
updates. The constant path selects an original operand so the symbolic
encoding and the constant fold agree on the retained NaN bits. Opposite
signed zeros with nsz still allow either sign. The sign test or fresh
choice is unnecessary when either operand is known nonzero. Integer
intrinsic conditions now use the existing path facts before constructing
the result choice. The timing probe isolates floating truth tests only.

Follow-up issues: none
