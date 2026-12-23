# Promoted division and shifts

A symbolic signed byte divided by another promoted byte can need nine
quotient bits. The extra sign bit covers -128 divided by -1. The minimum
division width also accommodates both signs of the SMT zero-divisor result.
Remainders fit the input width. Unsigned constant divisors larger than the
dividend range give zero quotient and preserve the dividend as remainder.

Path facts are used only during guarded simplification. The direct test
compares promoted division and arithmetic shifts with Bitwuzla primitives
and checks path bounds separately.

A direct probe on 76baac707 asked whether any of 64 independent signed
quotients of promoted symbolic bytes could fall below -128. All runs
returned UNSAT. Three paired medians including construction and solving
fell from 1.671 to 0.176 seconds at 32 bits and 0.627 to 0.157 seconds at
64 bits. This measures a synthetic query.

Follow-up issues: none
