# Simplify class masks, conversions and exact floating scale factors

Class tests use the smaller complement after merging the two NaN bits in
native mode. A test for zeros and subnormals, or infinities and NaNs, needs
only the exponent in bit-vector mode. Decode the x87 explicit integer bit
before using the exponent.

Signed one-bit integers denote zero or minus one. Unsigned ones denote zero
or one. These are exact in every mode. Larger constant choices use APFloat
on each arm only with a known rounding mode. In native arithmetic a unit
scale preserves the value or changes the sign, except that NaNs still get
an arithmetic NaN. A division becomes a multiplication only for an exact
normal reciprocal of a normal constant. Both perform one rounding.

Six alternating pairs against bb678c23e used 80 independent nondeterministic
conditions choosing 332 or -123, converted to float rounding upward and
checked below 512. Median verifier time fell from 175.5 to 13 ms native and
947.5 to 12.5 ms with --fp2bv. In native mode the 80 conversion queries
folded before solving. For 80 unconstrained floats divided by two rounding
upward and compared with 512, native time fell from 343 to 320 ms. SMT had
80 multiplications in place of 80 divisions. These are constrained intrinsics.
Ordinary operations and the finite-class control were already simplified on
these inputs and had essentially flat timings.

The local floating-point suite passed all 410 cases. The new directed
rounding control also passed both ways after switching the arithmetic
identities to constrained intrinsics to keep them through IR preparation.

Follow-up issues: none.
