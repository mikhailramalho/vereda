# Fold nonoverlapping copies in constant products

The drift report in #2311 records a slowdown in vereda/funnel_shift from
0.32 to 1.69 wall seconds. The two Tests artifacts (49624236491 and
51153171423) attribute 0.190 and 1.326 seconds to solving. The walk
took 0.001 seconds in each. At 3389c3433 and adadda605 (#2402) the
solver time changed from 0.160 to 0.620 seconds as sibling claims began
using separate assumptions. A local trace on 0bfedf554 shows ten
queries. The 64-bit left rotation alone spent 0.58 seconds in Bitwuzla.

The intrinsic shifts a concatenation. LLVM represents the corresponding
duplicated input word as a zero extension multiplied by a constant with
bits 0 and k set. For any w-bit value x that fits in k unsigned bits,
the product x + (x << k) has disjoint summands. The low k bits are x
and the high w-k bits are the low w-k bits of x. Concatenation makes the
equivalence visible before solving. This also covers padding between
copies and truncation at the word boundary. If any bit can overlap,
normal multiplication remains in place.

Three paired Release runs on CPUs 18–19 alternated main and the change.
All six proved the program. Median verifier time fell from 0.850 to
0.040 seconds and median solver time from 0.835 to 0.025 seconds.
The negative rotation test still fails verification. The term tests
compare both operand orders with a native multiplier at widths 3, 8,
17, 64 and 129 and check overlap at the first excluded width.

The other entries of #2311 remain independent of this change.
Follow-up issues: #2311.
