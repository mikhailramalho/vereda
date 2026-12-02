# Common floating facts across alternatives

On the #654 parent, an assumption that a floating value is in either [-10,-1] or [1,10] leaves a check for isnan(value). Both alternatives exclude NaN, but learning previously visited only conjunctive literals.

Encoder now joins the floating facts learned independently in two sufficient alternatives. Existing FloatBounds joins retain the interval hull and allow NaN whenever either branch does. No solver queries or global path-dependent cache entries are added. Exploration shares four splits, a depth limit of four, and a 32-node condition limit. Integer-only programs skip the analysis when no floating comparison metadata exists.

The unit tests cover common bounds, unrelated alternatives, negated ordered comparisons, unordered equality, conditional Boolean values and bounded fallback. They fail on the parent. The source reproducer drops from one check to zero, with safe and failing sibling-path regressions for float, double and x87 in both encodings. All 1,261 Vereda tests passed (42.87 seconds); the imported sample registered 164 tests with no failures (11.00 seconds).

Three hardness SMT dumps at unwind 3 retained their check counts. wrappers_normal_file-29 shrank from 34,287 to 32,851 bytes; fillercode_filler_pe_ci_file-74 and operatoramount_amount10_file-16 were unchanged. The performance runner reported no regressions: github_302 wall time was 9.25 to 9.03 seconds and 32_floppy was 166.28 to 162.83 seconds. The first store-chain run varied from 9.23 to 10.73 seconds; four isolated, alternating runs gave base/head/head/base CPU times of 8.89/8.95/8.73/8.73 seconds. These measurements do not establish a speedup.

Follow-up issues: #656 tracks comparisons over floating choices; #658 tracks x87 memory round trips.
