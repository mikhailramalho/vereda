# Cancel common candidate updates before forming an equality

The induction step tests a singleton candidate by moving negative terms
to the right. That hides a shared conditional increment from the existing
subtraction fold. Before separating the sides, Walk::holds now asks that
fold to strip shared additions from pairs with opposite coefficients.

At width w the pair contributes k times the difference modulo 2^w.
The coefficient stays in place, including when it is even or is its own
negative. There is no division by k. A conditional update cancels only if
both arms reduce to the same ordered pair. Terms have already been read
under the arrival's facts and extended to the candidate width. Range and
explicit modulus checks keep their original sums.

The extra pass is quadratic in the number of distinct candidate terms,
like the preceding coefficient collection. Each reduction uses the
existing bounded walk with memoization of shared choices.

## Measurements

Release builds at e858b2250 and with the change, LLVM 23.1.6, CPU 21.
Each of the nine tests/vereda/difference*.c fixtures ran with its two
declared RUN lines, using the SV-COMP wrapper for property files.
All 18 verdicts and induction-step sequences agreed, including the false
twins. The following are induction solve times in seconds at bound one.

| Safe fixture | Main 32 | Changed 32 | Main 64 | Changed 64 |
|---|---:|---:|---:|---:|
| difference_conditional_classes | 11.825 | 0.003 | 11.813 | 0.003 |
| difference_classes | 4.311 | 0.002 | 4.298 | 0.002 |
| difference_symbolic | 1.666 | 0.003 | 1.667 | 0.003 |

An independent arithmetic check enumerated every pair of inputs, common
increment and coefficient for widths one through five. The existing
terms_folding test checks shared and differing branches against Bitwuzla.

Follow-up issues: none
