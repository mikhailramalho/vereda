# Use the ordinary fallback when provenance expansion reaches its cap

The #809 candidate expansion in #836 initially included every object when
its 256-node array budget left a known tail unexplored. CI found that this
regressed 32_floppy from 36.98 to 135.09 seconds and lib_glob_append from
3.18 to 6.26 seconds. The extra candidates included unrelated private
objects, making their bytes subject to opaque-call havoc.

A subsequent version added an uncapped, memoized onlyExposed traversal to
prove that the remaining array held exposed IDs. It restored those two
fixtures, as measured below, but treated unexplained leaves as exposed
anyway. A stricter diagnostic variant rejected unexplained leaves; it was
not pushed. Neither version established a general invariant about stored
provenance, and the extra traversal defeated the ordinary search bound.

The review simplification removes that traversal, its memo and rollback
invalidation. Budget exhaustion uses precisely the same fallback as an
unexplained array: object zero and exposed objects, or the read marker
whose caller supplies that set. The normal walk still expands at most
256 distinct array nodes. It retains the existing memory-model assumption
that unexplained pointer reads range over exposed objects. This change
makes no broader proof of that assumption. Explicit known stores below
the cap still contribute their values, including private IDs.

The solver-backed unit covers stores, choices, unknown arrays and capped
explained and unexplained tails on ILP32 and LP64. Both capped tails must
include unrelated exposed objects and preserve unrelated private bytes.
Tests that depended on the removed cache and a different capped fallback
are removed.

Candidate recovery also makes bounds validation stricter. A pointer read
from a provenance array previously had no concrete candidates for the
bounds check. Safe and failing C twins now load a pointer from a symbolic
slot: index 1 into a two-element int array is valid, while index 2 must
report an array-bounds violation. Both pointer widths are tested. This is
an intentional behavior change beyond narrowing opaque-call havoc sets.

## Historical measurements before the review simplification

Both binaries use LLVM 23.1.6 and camada 0.27. The baseline is exact main
at ebbd4b6d; the corrected implementation extends #836 at cae9cc35.
Builds and suites use at most ten workers on CPUs 35-39 and 75-79.
Timing pairs reserve one physical core per pair, alternate build order,
and use each imported fixture's RUN flags.

| Fixture | Main wall s | Corrected wall s | Main peak MiB | Corrected MiB |
| --- | ---: | ---: | ---: | ---: |
| lib_glob_append, pair 1 | 7.22 | 6.92 | 160 | 172 |
| lib_glob_append, pair 2 | 7.02 | 6.92 | 162 | 172 |
| 32_floppy, pair 1 | 73.08 | 70.57 | 1483 | 1489 |
| 32_floppy, pair 2 | 72.78 | 71.97 | 1490 | 1507 |

Both builds prove lib_glob_append and report the expected failure on
32_floppy. The latter again has 321 symbols on both builds. Its walk takes
33.4-33.9 seconds on main and 33.7-34.1 seconds with the correction;
solving takes 36.5-36.7 seconds and 33.8-35.6 seconds respectively.
The capped PR's extra private-object havoc is absent. The glob correction
uses approximately 7% more memory than main while matching its time.

The eighteen-case guardrail uses seventeen archived ReachSafety tasks
from SV-Benchmarks f3feef51 with their YAML data models and unreach-call
property, plus uthash_SFH_test9-2.i with unlimited k steps and the default
host width. All verdicts match main. Combined CPU is 1665.70 seconds on
main and 1655.63 seconds with the correction, a 0.60% decrease. No task is
more than 5% slower; the largest archive memory increase is 6.1%.
These single paired screens establish no broad speedup.

The imported watchlist uses each fixture's RUN flags and a 200-second
wall limit, as does the archive screen. Wall times are seconds.

| Fixture | Main | Corrected | Verdict on both |
| --- | ---: | ---: | --- |
| 26_exStbKey | 3.31 | 3.21 | FAILED |
| 27_exStbFb | 132.83 | 127.83 | FAILED |
| 33_s3_srvr_blast_04 | 150.75 | 151.46 | FAILED |
| 11_cars | 24.13 | 24.33 | SUCCESSFUL |
| uthash, unlimited k | 103.41 | 97.70 | SUCCESSFUL |

An opposite-order uthash repeat takes 100.41 seconds on main and 98.90
seconds with the correction. Peak memory varies between 505 and 543 MiB
on main and between 519 and 543 MiB with the correction across the two
pairs. The archive's small file-46 gain also repeats: CPU 1.71 to 1.59
seconds in the screen and 1.52 to 1.44 seconds in the confirmation. These
small improvements are not the reason for the change; restoring the two
CI cases while preserving private-target soundness is.

The results above describe the previous implementation, not the review
simplification. Fresh validation against current main is recorded below.

## Validation after the review simplification

The baseline is GitHub main c62a777c. The independent #836 build is based
on merge f2da4767, with the unused memory header removed. A scratch merge
with #866 at 3afbf1dd adds only that PR's seven files relative to #836;
the CMake conflict retains both memory unit-test targets. Builds use
RelWithDebInfo, LLVM 23.1.6, camada 0.27 and mimalloc 3.7.0, and finish
before timing starts.

The independent build passes all 1659 Vereda selections, with one existing
skip. The combined build passes all 1660, with the same skip. Both pass
934 imported selections, including expected skips. Builds and suites use
CPUs 20-39 and 60-79. The new bounds twins run on both pointer widths:
main accepts both accesses, missing the invalid index 2; each corrected
build accepts index 1 and reports the expected bounds violation at 2.
The original reduced safe #809 reproducer still fails on main and passes
with candidate recovery on both widths.

The three-way local screen uses the same archived seventeen ReachSafety
tasks and uthash configuration described above, plus seven watchlist
fixtures with their RUN flags. Each fixture rotates build order on one
physical core, with nine workers on CPUs 31-39, a 200-second wall cap and
6 GB address-space cap. No own build or suite overlaps the timings. All
75 executions complete and retain their verdicts. The eighteen-case CPU
totals are 1655.63 seconds on main, 1653.07 for #836 alone and 1657.66
for the combination. This shared-host screen establishes no broad gain.

| Task | Main CPU s | #836 | +#866 | RSS change #836 / +#866 |
| --- | ---: | ---: | ---: | ---: |
| P05/40+ring02 | 109.0 | 109.96 | 109.96 | +1.3% / +1.9% |
| P05/41+ring01 | 99.68 | 98.57 | 99.57 | +3.0% / +3.1% |
| P05/44+ring02 | 103.52 | 103.33 | 101.9 | -0.5% / +0.7% |
| P05/47+ring01 | 112.03 | 112.08 | 114.03 | +0.4% / -0.6% |
| gcd1+newton2_5 | 115.39 | 115.11 | 114.25 | +13.6% / +7.0% |
| gcd1+newton3_5 | 111.62 | 112.88 | 111.86 | +0.8% / -2.8% |
| gcd2+newton3_7 | 111.5 | 111.43 | 113.08 | +2.7% / +1.6% |
| coral20 | 114.04 | 113.1 | 112.73 | +0.2% / -1.3% |
| hardness100/46 | 1.46 | 1.48 | 1.43 | -0.0% / -0.1% |
| hardness50/76 | 1.03 | 1.03 | 1.04 | +0.0% / +0.0% |
| lazyMod/brp2.4 | 125.17 | 125.72 | 124.62 | -0.2% / +0.3% |
| log5 | 117.42 | 118.45 | 118.54 | -3.7% / +3.1% |
| poly8 | 118.19 | 117.96 | 119.46 | -0.4% / -0.2% |
| softmax7 | 119.48 | 115.74 | 119.46 | -0.3% / -0.3% |
| cs_fib_longer | 89.18 | 89.76 | 90.09 | +1.5% / +1.2% |
| hardness100/172 | 8.42 | 8.42 | 8.41 | +0.4% / -0.1% |
| Fermat20 | 91.69 | 91.47 | 91.4 | +0.5% / +1.3% |
| uthash | 106.81 | 106.58 | 105.83 | -0.9% / -1.8% |
| 32_floppy | 89.96 | 91.61 | 113.77 | -1.1% / +1.4% |
| 27_exStbFb | 96.79 | 96.16 | 96.37 | +3.9% / -1.2% |
| 33_s3_srvr_blast_04 | 161.23 | 153.09 | 132.85 | -1.0% / +0.3% |
| 11_cars | 23.67 | 24.69 | 24.51 | -7.1% / -7.9% |
| lib_glob | 20.28 | 18.54 | 19.67 | -11.7% / -11.7% |
| lib_glob_append | 8.88 | 7.19 | 7.11 | +2.5% / +1.2% |
| 26_exStbKey | 3.49 | 3.54 | 2.88 | -0.0% / -34.0% |

The initial gcd1+newton2_5 RSS increase is 13.6% for #836 alone. Two
opposite-order confirmations reduce it to 0.6% and 7.9%; CPU changes are
-5.3% and +6.3%. Their wall/CPU differences show shared-host contention.
All verdicts remain SUCCESSFUL. The initial memory increase does not
persist above 10%, but these pairs are not a stable speed measurement.

For 32_floppy, the independent #836/main CPU pairs are 82.76/86.15 and
88.74/83.18 seconds. Combined #836+#866 takes 104.68 and 107.10 seconds,
so its roughly 25% slowdown repeats while its walk stays near 27 seconds
and 321 symbols. The extra cost is in the final solve. Attribution against
#866 alone on the same main revision is checked separately.

A fourth build merges #866 at 3afbf1dd into the same main c62a777c,
without #836. Its two opposite-order floppy pairs take 112.54/86.82
and 112.07/91.69 CPU seconds (#866/main), with matching FAILED verdicts.
The slowdown therefore also exists without candidate recovery; #873
tracks this newer-main regression. Do not attribute it to the cap
simplification, or use the old-main field-read gains to dismiss it.
#866 and #867 landed while the comparisons were running; #873 therefore
now tracks a regression already present on main.

## Recheck after #866 and #867 landed

Main advanced to 4970990f during validation. The final branch merges it,
keeping both candidate and havoc provenance unit targets. A baseline tree
is byte-for-byte identical to that main revision. Both builds are rebuilt
before timing; the final branch again passes all 1660 Vereda selections
with one existing skip and all 934 sampled imported selections.

The targeted final comparison uses four workers on CPUs 31, 33, 35 and
37, with the same caps and no own builds or suites running. CPU seconds
and process peak RSS changes are:

| Fixture / pair | Main CPU s | #836 CPU s | RSS change |
| --- | ---: | ---: | ---: |
| gcd1+newton2_5 / main first | 115.49 | 108.79 | -13.9% |
| gcd1+newton2_5 / head first | 110.46 | 117.72 | -7.2% |
| 32_floppy / main first | 111.23 | 105.19 | +1.6% |
| 32_floppy / head first | 106.99 | 113.62 | -0.1% |
| lib_glob | 17.45 | 14.89 | -14.7% |
| lib_glob_append | 8.12 | 6.4 | +2.6% |

All twelve executions retain their verdicts. The two-pair CPU means for
gcd1+newton2_5 are 112.98/113.26 seconds (main/#836); for floppy they
are 109.11/109.41. Each opposite-order pair changes in a different
direction, so no stable time difference is established. The earlier
memory flag does not repeat. Glob's time decreases are observations on
this shared host, not benchmark-box claims. CI bench remains the separate
regression gate. The higher floppy solve time already belongs to main
and remains tracked in #873; candidate recovery does not fix it.

Follow-up issues: #409, #873.
