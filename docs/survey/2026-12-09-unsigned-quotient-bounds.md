# Bounds for abstract unsigned quotients

K-induction initially represents division with uninterpreted functions. For a
constant nonzero unsigned divisor, that allowed impossible models such as a
positive quotient of zero, requiring the exact-division retry.

The abstraction now constrains the quotient to at most `UMAX / divisor` and its
product with the divisor to at most the dividend. The first bound prevents that
product from wrapping. These necessary conditions keep every actual quotient;
they allow smaller quotients and retain exact confirmation for SAT results.
Signed division, remainders and symbolic divisors are unchanged.

A checked C induction step now proves its division abstraction UNSAT at both
32 and 64 bits, where main needed exact confirmation. False-property controls
still fail. Exhaustive small-width tests cover actual quotients, wrapping
products, high-bit divisors, zero and one, temporary exact confirmation and
solver renewal.

Validation: nine focused configurations, 3,706 own tests and 16 imported
division/remainder tests pass. Five existing own tests remain skipped.

The original `vnew1` task remains UNKNOWN on both versions. This improves the
abstraction used by checked induction steps; it does not complete that proof.
Part of #1271; the remaining vnew1 proof is still open. No target-proof or
performance gain is claimed.
