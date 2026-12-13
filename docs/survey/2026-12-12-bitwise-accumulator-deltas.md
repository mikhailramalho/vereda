# Bitwise coefficients in coupled accumulators (#1075)

## What remained opaque

The December 7 example `2*q + 1` already works on the comparison binary
with a symbolic outer bound. Since #1405, InstCombine's `or disjoint`
survives IR preparation. LLVM 23 scalar evolution (SCEV) reads a constant
left shift as multiplication and a marked OR as addition.

There is still a gap when the disjointness depends on a recurrence. Start
an unsigned long `q` at `-4UL` and add two on every iteration of the inner
loop. Both header phis carry an even value, including across wrap. Yet the
prepared IR for `(q << 1) | 3` has a plain OR. The same happens with a
symbolic low field `tag = input & 3`. SCEV reports an unknown for the OR
and for the inner sum. By the time the outer matcher asks for the inner
exit value there is no recurrence to substitute.

## Recovering the addition

At the end of IR preparation, consider either operand of a scalar OR as
a low field. A constant or a constant AND mask bounds the field to its
lowest `n` bits. Mark the OR disjoint only after proving that the other
operand is divisible by `2^n`. The original opcode remains in place.
The encoder still requires its independent known-bits check to use an
adder. Input and model flags are still stripped.

The worklist asks for a number of zero low bits on an SSA value.

* Constants discharge the obligation directly.
* A constant in-range left shift supplies that many zeros. Only the
  remaining demand reaches the source.
* Addition and subtraction preserve divisibility modulo the word size.
  OR and XOR preserve common zero bits. Check both operands.
* For a phi check every incoming value, including the entry and backedges.
  Unsupported producers fail the proof.

Record the strongest demand seen per value. A revisit with a weaker or
equal demand adds nothing. The width bounds the demands. To see why a
cycle is sound, consider the first dynamic definition to violate a proved
obligation. Its operands, or the selected incoming value of a phi, were
defined earlier and meet the required obligations. Each transfer therefore
rules out that first violation. An odd entry or an odd increment breaks the
proof even if a cyclic edge was visited first.

This gives SCEV the missing fact before it builds the inner recurrence.
No second integrator or change to the acceptance conditions in
`Loops::match` is needed. At flattened iteration `r`, the shifted value
is `4*r - 8` modulo the word size. For a low field `b`, the sum of the
first `k` deltas is `k*(2*k - 10 + b)`. The tests check fields 1, 3 and
a symbolic two-bit field together.

## Checks

The disjoint twins run 1000 outer iterations of nine updates each with
an unwind bound of two. The overlap twins use a unit increment, so every
second shifted value shares bit one with 3. Replacing OR by addition there
would increase the result by 514 and reverse both assertions. The outer
count of 257 exceeds the walker's small constant loop cutoff. The bound
of 260 lets the original loop finish when the proof is refused.

Against main (d7e67cdc8), all 92 runs on 56 existing accumulator,
disjoint-index and imported array summary tests kept their verdicts.
At both widths the new disjoint twins went from unwinding failures to
SUCCESSFUL and a user assertion failure respectively. The overlap twins
kept their correct verdicts. Clang ASan+UBSan agreed on all four tests
at both widths, with the 32-bit binaries run under user-mode emulation
because the sandbox rejected direct execution.

Follow-up issues: cubic accumulator recurrences remain separate (#1076).
