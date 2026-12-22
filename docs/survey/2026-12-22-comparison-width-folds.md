# Comparisons and overflow checks at construction

Subtraction and XOR vanish exactly when their operands agree. Equality
also permits cancellation of a common operand of addition or XOR, the
same position of subtraction, or two complements. These are identities
modulo the original width. Peel iteratively, including when cancellation
exposes a constant comparison that can use the existing inverse map.

For a comparison against a constant, a different constant on one arm of
a small choice rules that arm out. Use the existing limit on the remaining
expression. Two choices over the same pair of constants reduce to their
guards, aligning reversed arms and ordering the pair at the requested
signedness. For a signed comparison between a zero extension and a
constant, a negative constant is smaller. Otherwise use the unsigned
comparison, which already handles constants outside the narrow width.

The overflow folds use unsignedBits and its cached range information,
independent of transient branch facts. Two nonnegative signed operands
can be subtracted safely. For signed addition and the remaining signed
subtractions, require a spare bit beyond each signed width. For a product
use the sum of the input widths. A sign-extended input already contributes
a sign bit. When both inputs are nonnegative leave one extra bit for a
signed result. Unknown full-width operands keep their checks.

## Measurements

Release builds at ff7767578 with LLVM 23.1.6, Bitwuzla 0.11.1 and both
widths of C models. Scale shared_subtraction_key to 20,000 iterations
and run at -m64 with --no-summarize-array-loops --unwind 20001. The two
calls return key minus input at unsigned long width. Both builds prove
the equality equivalence for every input. Medians from three alternating
pairs, including the front end for wall time, were as follows.

| Metric | Base | Change |
| --- | ---: | ---: |
| Walk seconds | 0.813 | 0.657 |
| Solver seconds | 0.738 | 0.000 |
| Wall seconds | 1.80 | 0.90 |
| Peak RSS in KiB | 215,264 | 108,688 |

A single paired run of each solver-sensitive control used its regression
flags and a 4 GiB address limit. The first three changed their SMT dumps,
so the wall times include solver-order effects. Treat these single runs
as checks for regressions on a shared host.

| Control | Base seconds | Change seconds | Both |
| --- | ---: | ---: | --- |
| return_address run 2 | 61.77 | 51.80 | SUCCESSFUL |
| incremental-26 | 115.78 | 104.23 | FAILED |
| 33_s3_srvr_blast_04 | 180.81 | 153.60 | FAILED |
| github_939 | 3.91 | 4.41 | FAILED |
| github_1068 | 8.61 | 8.52 | UNKNOWN through bound 8 |

A repeated pair for github_939 took 3.24 and 3.33 seconds, with
10.924 and 10.934 billion user instructions. For github_1068 both
versions used 20.19 billion user instructions.

## Checks

The direct solver oracle covers widths 1, 2, 7, 8, 32 and 65, both
orientations of promoted choices, extreme constants, masks, shifts,
remainders and every pair of narrower extension widths at 2, 7 and 8
bits. The Boolean facts test retains exclusions from both inputs after
cancellation and checks an adjacent feasible value.

The first local CTest run lacked the C model bitcode. After building
both model libraries the full focused selection passed 938 tests with
20 FUTURE skips. The final oracle, Boolean facts and two architecture
runs of shared_subtraction_key passed separately.

Follow-up issues: none
