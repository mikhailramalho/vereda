# Conditional stores and bitvector slices

A symbolic read through a conditional update of one array can reuse the
read of its original array. Compare at most eight writes per arm. Equal
prefixes and equal bases allow displacement comparisons modulo the index
width. Different constant object prefixes prove disjointness. A possible
alias stops the search. An exact hit hides older writes, but a one-sided
hit still needs proof that the other arm is the common base. Only that
base gets a recursive read, subject to the existing select depth limit.
Constant indices retain the shared read budget and nonlinear guard checks.

The constant probe and normal extraction now use the same slice walk.
Single-operand steps are iterative. Splitting across padding or a
concatenation spends one of 64 steps shared by the two sides. For a
left shift by L followed by a logical right shift by R, with L <= R < W,
the remaining source bits are [W-L-1:R-L], padded with R zeroes. The
same rule applies to multiplication by a power of two. Arithmetic right
shifts copy the original sign bit, including a slice wholly in the
padding. Bit masks on a sign extension can use a zero extension if the
mask discards all padding.

OR and XOR cannot set a bit above the highest possible operand bit.
An extract whose interval wraps still fits in its field. Unsigned
division by a symbolic positive interval [a,b] maps [l,h] inside
[l/b,h/a]. If the interval includes zero, the all-ones SMT result
precludes that bound.

## Measurements

Compared two release binaries from 99704ec3d and this change using
LLVM 23.1.6, Camada 0.27 and Bitwuzla 0.11.1 on CPUs 10–19.
The quotient controls use two nondeterministic unsigned longs x and y,
d = (y & 255) + 3 and a call to __VERIFIER_error when x / d > ~0UL / 3.
The false twin uses >=. Full frontend and solver instruction counts are
means of two runs each in base, change, change, base order with perf stat.

| Check | 32-bit base → change, M instructions | 64-bit base → change, M instructions | Verdict |
|---|---:|---:|---|
| Quotient upper bound | 257.6 → 226.6 | 412.6 → 227.0 | SUCCESSFUL |
| False twin | 258.9 → 259.0 | 464.5 → 464.3 | FAILED |
| Conditional stores | 587.5 → 587.7 | 588.1 → 588.4 | SUCCESSFUL |

The safe quotient check folded during the walk. The solver previously
spent 7 ms at 32 bits and 46 ms at 64 bits. The false twin still reached
the solver. In the store control a 32-iteration loop conditionally
writes `a[k+1]` and `a[k+2]` and checks the unchanged `a[k]` at a symbolic
index in [0,1023]. This case showed no measurable instruction reduction.

In a single pair of runs of `mem_lambda_conditional_stores` with
`--unwind 20001 --property unreach-call`, both versions reached the
expected unwinding failure. Instructions went from 15.686 to 15.608
billion at 32 bits and 15.720 to 15.715 billion at 64 bits.

Side-by-side tests with the standard 4096 MiB address space and 300 s
limit gave the following wall times. The paired binaries preceded the
final guard for a contradictory, empty divisor interval. The final
binary reproduced the baseline first SMT dumps for both floppy runs,
`return_address` at unwind 5 and the pointer round-trip table. Timing
varied under concurrent load, so I draw no speedup from these controls.

| Test | Base → change, seconds | Peak MiB | Verdict |
|---|---:|---:|---|
| 32_floppy | 49.9 → 49.6 | 1238 → 1247 | FAILED |
| 32_floppy run 2 | 75.0 → 74.6 | 1248 → 1253 | FAILED |
| return_address | 10.2 → 7.6 | 105 → 107 | SUCCESSFUL |
| return_address run 2 | 78.6 → 82.3 | 123 → 123 | SUCCESSFUL |

An early version changed constant-index reads and preserved a wide
zero-prefixed concatenation when a low mask was redundant. This prevented a narrow comparison and changed
the solver input. The two 32_floppy runs took 71 and 182 seconds.
Retaining the canonical zero extension for a low mask on a concatenation
restored both first-query dumps byte for byte. A separate test caught
the exposure of an expensive guard under constant-index reads. Those
reads retain their existing policy.

The focused CTest selection covered 530 cases. Native Bitwuzla
equivalence tests exercise slices through 129 bits, shifts up to the
word width, symbolic divisors including zero, and both guard
orientations with and without a may-alias store.

## CI mask regression

The first CI comparison against ff7767578 found a solver regression on
`esbmc-incremental-smt/incremental-26` (58.86 to 80.05 seconds wall)
and a gain on `esbmc-nonz3/33_s3_srvr_blast_04` (100.81 to 52.75).
The first differing formula on the regression split a 64-bit mask on
eight loaded bytes into a mask on one byte and seven unmasked loads.
The local pair reproduced the slowdown (96 to 132 seconds) and the
gain (154 to 81 seconds). Both verdicts remained FAILED.

Splitting only when a half was zero still slowed the induction case.
Restricting the rule to high-bit alignment masks restored the first
base and step queries there but made the second case slower. Keep
distribution over a concatenation only when one side is a constant
with a nontrivial mask. This preserves the original symbolic word
when both operands are variable. The first base and step dumps of
the induction case and the first dump of the second case now match
main byte for byte. This trades away the incidental solver gain on
the second case. The safe quotient control still needs 12% and 45%
fewer instructions at 32 and 64 bits respectively.

Follow-up issues: none
