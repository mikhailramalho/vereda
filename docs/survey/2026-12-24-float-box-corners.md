# Checking corners during floating box splits

A counterexample near the endpoints can leave midpoint search splitting
for a long time. In the branching pass, enumerate the corners of the
initial narrowed box by toggling each varying floating input between
its two endpoints. Hold other inputs at their middle values. Check one
new assignment only when a split leaves both children open, stopping
when the combinations run out. This adds at most one point evaluation
per such split. Many inputs can still leave corners unexplored.

A certain hit returns Reached for exact solver validation. No point
evaluation discards either child or refutes a claim. The linear pass
and the split order are unchanged.

## Measurements

Wall seconds on a shared machine, LLVM 23, Bitwuzla, SV-Benchmarks
neural-networks/prop_bool_v8_c8_unsafe.c-amalgamation.i with
`-m32 --property unreach-call --incremental-bmc` and optionally
`--k-induction`. Limits below apply only to measurements.

| Run | Base d403524df | Original 6c2a12735 | With corners |
| --- | ---: | ---: | ---: |
| BMC | 32.64 | >100 | 19.96 |
| k-induction | 55.87 | >100 | 48.49 |

All completed runs found the bug. The new branching pass reached a
proposal after 561 boxes in both modes (0.067 and 0.304 seconds).
Individual timings vary with load.

For safe SLL cases 3 through 5 with 2, 3 or 4 inputs and two hidden
layers of width 4 or 8, the base timed out on all 18 in 12 seconds
each. The original and revised passes proved all 18. With widths 12,
16, 20 and 24 the original proved 18 of 36 within 25 seconds and the
revision retained those proofs within 30 seconds. Two apparent gains
disappeared with matched 60-second limits. Both versions proved
3x12x12x1 case 3 in 15.6 seconds and 3x20x20x1 case 5 in about 19.5
seconds, with identical box counts.

Both passes proved the three Newton controls. Across all three builds,
conv1d_4_unsafe and two unsafe SLL controls failed as expected,
cartpole_4_safe and the 4x4x4x1 unsafe case 2 timed out at 14 seconds,
and 27_exStbFb and lib_tanhf retained their verdicts in under 1.1
seconds each. This is a reconstructed sample. The original survey's
c4 and c4_5safe aliases could not be identified with certainty.

The opposite-endpoint test reaches a proposal at both pointer widths
and the exact solver confirms the violation. All 196 focused tests
passed. The random box tests (seeds 11, 23 and 101, 200 rounds each)
checked 566 refutations against the solver with no disagreement.

Follow-up issues: none
