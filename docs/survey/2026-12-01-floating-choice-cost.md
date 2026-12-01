# Restrict floating choice rewrites after performance CI

PR #662 performance CI found lib_expf_false and lib_sinf_false wall-time regressions of 1.9x and 2.9x. The original three-test timing sample did not exercise these piecewise floating library functions. This entry supersedes the one-arm acceptance rule and global comparison normalization described in floating-choice-comparisons.md.

The ablation used immutable parent, swap-only, split-only and original-head binaries, three rotated runs of each test, pinned to exclusive cores 4-7. Median process CPU seconds were:

| Test | Parent | Swap only | Split only | Both |
| --- | ---: | ---: | ---: | ---: |
| lib_expf_false | 5.98 | 5.94 | 11.20 | 11.21 |
| lib_sinf_false | 5.45 | 5.41 | 15.99 | 15.78 |

Splitting causes the regression. The expf formula shrank from 5,847 to 5,748 bytes, and sinf from 13,162 to 13,114, but moving comparisons outside a piecewise FP value changes bit-blasting enough to slow solving. Smaller formulas were not a useful cost measure here. Swapping ordered comparisons alone did not measurably change timing, but there is no reason to change unrelated formulas.

The revised rule requires both arm comparisons to become constants. A symbolic arm therefore cannot escape into the final formula. Normalization of greater-than and greater-or-equal is restricted to speculative arm comparisons, where it permits matching the minimum guard; retained opaque comparisons use the original fp.gt/fp.geq construction. The shared four-split and 32-node limits remain.

The revised expf and sinf SMT dumps match the parent byte-for-byte. Separate paired three-run medians were 5.97 to 5.97 CPU seconds for expf and 5.47 to 5.44 for sinf (wall: 6.00 to 6.00 and 5.50 to 5.47). The minimum source regression still removes its check in all six type/encoding configurations. The unit test now explicitly requires an unrelated choice with only one constant comparison arm to keep the native FP comparison shape, in addition to its solver-equivalence checks.

All 1,262 Vereda tests passed in 40.43 seconds, including the shape regression and all six minimum configurations. The imported sample registered 164 tests with no failures (7.68 seconds).

Follow-up issues: #661 tracks choice provenance through bit representations; #658 tracks x87 facts across memory round trips. Partial symbolic-arm rewrites are deliberately rejected by this change.
