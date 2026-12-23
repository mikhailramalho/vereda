# Guarded polynomial identities for array summaries

In the ss and indp families the array writer, intermediate readers and
last assertion use different expressions for the same polynomial.
The ordinary bit-vector query still contains frame choices, products
and extensions of truncated indices. For example, subtracting the
square of i and twice i from the square of i+1 leaves a constant
increment. The exact reduction of #2505 needs that identity for an
arbitrary iteration and an arbitrary accumulator.

Keep products in the original ring while summarising array writers
and consumers. Cancel common additive terms, select the written arm of
a frame choice, and try lifting low slices or narrow additions back to
the width of the comparison. Record each selected guard and require
each lifted expression to equal the original one. Use the existing
univariate polynomial normalizer on the difference at the comparison
width. Only a zero result and a solver proof of all side conditions
under the execution guard establish equality. In particular a truncated
index that can wrap cannot silently become a wide index. The same rule
proves exact reduction steps. A nonempty reduction can expose its final
value directly when the solver excludes zero trips.

Unsupported identities keep their original comparison or the existing
exact step query. No loop check or trip span proof is removed. On
array_tiling_poly6 a positive signed length can still exceed the number
of eight-byte elements addressable with a 32-bit pointer. The original
ILP32 task still times out after summarising two of its three loops.

## Measurements

Ran all 95 array-invariants rows with the wrapper, incremental BMC and
k-induction at each task's architecture and property, 60 seconds per
row. Times sum wall seconds for solved rows on a shared host.

| Build | Correct | Wrong | Timeouts | Solved seconds |
| --- | ---: | ---: | ---: | ---: |
| ee9b7d23c | 28 | 0 | 67 | 11.52 |
| Guarded identities | 36 | 0 | 59 | 23.69 |

All 28 prior proofs remain. The eight new proofs are ss1 through ss4,
ssina and indp3 through indp5 in 0.37 to 0.72 seconds each. All eight
additional false twins failed verification correctly in 0.57 to 0.72
seconds. Preserving product widths only in writers missed indp4 on
a separate replay because the reader rebuilt narrowed products.

The new direct solver test checks that removing either the chosen-arm
condition or the lifting condition admits a counterexample. The C twins
exercise composed updates and a changed constant at 32 and 64 bits.

The focused induction, summary, array, reduction and polynomial runs
covered 3,904 tests with 3,605 passing, 299 skipped and no failures.
The initial run overlapped relinking and 146 launches could not open
the executable. Repeated the entire affected prefix on the final build.
Counting each final result once gives 3,632.47 summed test seconds.

Follow-up issues: #1736
