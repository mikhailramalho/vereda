# Complemented guards on unsigned addition (#1827)

For w-bit operands let M = 2^w - 1. The unsigned value of `~b` is
M - b, so comparing a to `~b` tells us the order of the mathematical
sum a + b relative to M. Comparing b to `~a` yields the same order.
Equality is safe. The inclusive reverse `~b <= a` alone leaves a carry
undecided.

The paired order analysis intersects unsigned comparisons in both
orientations using the existing path snapshot and decision budget.
A carry accepts only the greater-than rows. A signed comparison with
the complement has a different interpretation and cannot be substituted
for the unsigned guard. When the result is undecided the range check
still runs.

## Checks

On main at `cca6b3aed` the guarded addition with
`--unsigned-overflow-check` left one check on both ILP32 and LP64.
The new decision leaves zero. The checked builtin on both branches
and the ordinary addition now give `(assert false)` without `bvuaddo`
at both widths. Running the three fixtures without the dump flag on
both binaries gave the same six verdicts, including both failing
assertions for the inclusive reverse guard at each width.

The unit test checks all 64 assignments to two three-bit operands for
every satisfiable pair of complemented unsigned comparisons, including
repeated predicates and both polarities. The encoder tests widths 1, 8,
32, 64 and 128, unrelated operands, signed guards and snapshot restoration.

Follow-up issues: none
