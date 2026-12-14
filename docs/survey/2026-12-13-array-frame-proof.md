# Proving independence of array iterations (#1799)

For a counted loop, choose any iteration k and walk it from the entry
memory. Every guarded store must hit the proposed cell k, even one
that writes back the previous value. Every load must miss the cells
of all other iterations j. The byte overlap test includes partial and
wrapping accesses. A first interfering operation would have the same
guard and address in this walk as in execution. This also catches a
read used only by a check or branch.

A single affine store with obviously disjoint reads can discharge this
statically. Otherwise the walker tries a symbolic iteration with private
claims and trace, restores the bindings, and asks whether a violation
is possible. Only UNSAT admits the summary. A called function can
supply a proposed base by substituting the first index into a store
address. Even a conditional first store must pass the same proof.
The model keeps the last guarded write per cell, the old value if no
write ran, and independent nondeterministic choices per iteration.

The exact entry state suffices here. Havoc as in #1782 would discard
values the resulting lambda needs. Effects outside the recorded loads
and same-width integer stores, unbounded subloops, and unproved spans
fall back to unrolling. The access proof cannot replace the scalar
recurrences computing header and exit values.

## Results

With LLVM 23.1.6, I ran each C summary test configuration on c53ae6ea6
and this branch, alternating order on four local cores. At unwind 4,
heap, nested callee, untouched suffix and repeated inner store examples
all went from unwinding failures to SUCCESS at both widths. A callee
writing fresh values exposed the expected assertion failure instead
of an unwinding failure. Index, alias, late store and check-only read
controls still unrolled and exposed their real violations.

In the other 141 configurations, verdicts and per-run summary, check
and unwind counts matched. The scalar cases gained no new summaries.

| Existing family | Runs | Summaries on either version |
| --- | ---: | ---: |
| Count only and nested | 9 | 9 |
| Other accumulators | 11 | 11 |
| Coupled | 29 | 25 |
| Varying steps | 28 | 32 |
| Bitwise (#1760) | 8 | 4 |
| Matrix and other | 56 | 76 |

Total elapsed time across those runs was 32.89 vs 32.85 seconds, peak
RSS 135.3 vs 137.3 MiB. The 47 already summarised non-count cases
spent 72 vs 75 ms walking in total. These short local timings give
only a rough overhead check.

Native 32- and 64-bit runs covered all 27 input pairs of the repeated
store example and a deliberately wrong assertion. Raw IR controls
exercise a final header access, a 64-bit count spanning the full
32-bit address space, and a 129-bit count which crashed the old span
calculation. All three now unroll.

Follow-up issues: #1834.
