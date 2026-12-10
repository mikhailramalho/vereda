# Ranges for unsigned remainder with a symbolic divisor

Issue #1058 asks for bounds on `x % d` when `d` is symbolic but positive.
Range analysis previously handled only constant divisors.

The unsigned range walker now visits both operands of remainder. For a
nonempty divisor range with lower bound greater than zero, the result lies
between zero and `min(max(x), max(d) - 1)`. With an unknown dividend it uses
`max(d) - 1`. Zero-reaching and signed remainders stay conservative, and
path-specific facts stay in the per-query cache.

An exhaustive unit checks every nonempty unsigned interval pair with positive
divisors at 2, 3 and 4 bits: 565,160 valuations. Additional checks cover
8-, 32- and 64-bit boundaries, symbolic divisor expressions, contradictory
facts and isolation between paths. The old implementation fails this unit.

At both C data models, the positive source regression retains one check on
main and zero after the fix, with SUCCESSFUL unchanged. The nearby false
comparison still gives FAILED on both versions. No benchmark speedup is
claimed.

The own suite has 3,715 passes and five existing skips, with no failures.
All 28 active integer, division and remainder imported tests pass.
