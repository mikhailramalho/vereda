# Balance larger floating-point PHI values (#743)

Recorded 2026-12-02. Baseline is main ff96d76d. This extracts a measured
performance improvement from #743; the large-join correctness work stays
in that separate PR.

## Isolate the source of the gain

The original change balances the block guard, memory joins and PHI values
together. A diagnostic build switches those three components independently.
Its control preserves the original order. Each screening configuration
below ran once, with the existing tests and their multi-property flag.
Numbers are local wall seconds, not predictions for CI hardware.

| Configuration | lib_erff_false | lib_sin_false | lib_logf_false |
| --- | ---: | ---: | ---: |
| Main | 11.31 | 4.03 | 2.04 |
| Diagnostic control | 11.53 | 4.09 | 2.14 |
| Balanced guards only | 11.40 | 8.60 | 3.78 |
| Balanced PHIs only | 4.33 | 10.57 | 2.03 |
| Balanced memory only | 11.44 | 4.03 | 2.00 |
| All three | 4.47 | 12.09 | 6.38 |

The erff gain comes from value joins. Reached return blocks have five
arrivals for erf_d, three for sin/cos, four for quadrant, and four for
logf/log1pf under the test's non-NaN assumption. These are reached arrivals,
not necessarily the number of static LLVM predecessors. Without the
assumption, logf's five-way case is also neutral: 1.47 to 1.45 seconds
in a separate screening.

## Retained policy and equivalence

Balance only scalar floating-point PHIs with at least five arrivals.
The cutoff is a performance heuristic supported by the measurements,
not a soundness boundary or a promise that every larger FP join improves.
Other PHIs, the block guard and memory joins keep their original order.
No runtime flags or diagnostic logging are retained.

The balanced value chooses the right half if any guard in that half holds,
then applies the same rule inside each half. It therefore selects the last
matching arrival, just like the original chain, even if guards overlap.
If none holds, both choose the first value. Split guards use the existing
past(block guard) operation, so this equivalence is required where the
block executes. The value-selection depth becomes logarithmic. Floating
arithmetic, comparisons and leaf values are unchanged, including NaNs,
infinities and signed zeros. Split guards are recomputed in linear order
at each split, costing O(n log n) t.lor lookups per floating-point PHI;
Terms memoization shares the constructed nodes. Guard order is retained
because the guard-balancing screening regressed sin and logf.

Two broader non-floating policies were screened separately on 32_floppy,
with guards and memory still unchanged. The baseline took 68.23 wall
seconds and 1,475 MB. Balancing all PHIs took 122.83 seconds and 1,847 MB;
limiting it to at least five arrivals still took 91.46 seconds and
2,033 MB. These single screenings justify excluding those policies here;
they are not universal claims about integer or pointer joins. The rewrite
is valid for those types too, but the observed performance is worse.

## Validation and local measurements

RelWithDebInfo, LLVM 23.1.6, camada 0.26, mimalloc 3.7.0. Builds, tests
and benchmarks use logical CPUs 20-39 and 60-79. Both immutable binaries
are built from the same baseline; only this walker change differs.

All 1,398 Vereda tests pass without failures, with one existing KNOWNBUG
skip. All 6,537 imported tests finish without failures, with 3,477 skipped.
Both suites use 40 workers. New source tests exercise four-, five- and
six-arrival choices, float and double on both pointer widths, signed
zeros, infinities and a NaN result. Failing counterparts target mode 4 or mode 5
only after the full value join, checking that violations through both
upper-half arms remain reachable. All 14 focused join configurations
pass after this test-only review refinement; the prepared IR still has
six incoming values in choose before the assertion restricts the failing mode. For this baseline comparison, the frozen candidate binary is
byte-identical to the one used by these suites.

Three sequential baseline/candidate repetitions of lib_erff_false give
median CPU 11.253 to 4.368 seconds and wall 11.295 to 4.388 seconds, about
61% less wall time. Peak memory is 492 MB on baseline and 436-437 MB on
the candidate. Every run reports the same two failing properties.

The requested watch list reports no regressions by tests/bench.py's
thresholds. The component-isolation candidate constructs the same retained
value joins as the final implementation:

| Test | Baseline wall s | Candidate wall s |
| --- | ---: | ---: |
| lib_erff_false | 11.75 | 4.61 |
| lib_sin_false | 4.27 | 4.26 |
| lib_logf_false | 2.20 | 2.15 |
| 32_floppy | 72.81 | 72.76 |
| 33_s3_srvr_blast_04 | 172.61 | 172.17 |
| 27_exStbFb | 171.82 | 172.63 |
| 11_cars | 68.01 | 67.78 |
| lib_expf_false | 5.64 | 5.79 |
| lib_sinf_false | 5.42 | 5.44 |

A second ten-test floating-point watch list, using the final production
implementation, also reports no regressions: erff 11.63 to 4.54 seconds;
sin 4.41 to 4.23; logf 2.20 to 2.16; tanhf 6.72 to 6.72. The remaining
cases cover pow, its symbolic exponent, lrint, fdim, atan and cabs. Small
changes in these single comparisons are treated as neutral.

## ECA comparison

The full 1,263-task ECA comparison uses sv-benchmarks 5092e58a00,
BenchExec 3.37, each YAML data model, incremental BMC, unreach-call,
60 CPU seconds and 4 GB per task. Baseline runs first, then candidate,
with 40 workers on CPUs 20-39 and 60-79. Workers share hardware threads.
Both memory banks are allowed for each run so the aggregate reservation
fits; the per-task limit and CPU assignment are unchanged.

| Metric | Baseline | Candidate |
| --- | ---: | ---: |
| Correct answers | 142 | 142 |
| Wrong answers | 0 | 0 |
| Timeouts | 1,121 | 1,121 |
| Total CPU seconds | 71,197.8 | 71,185.2 |
| CPU seconds on 142 common correct tasks | 3,101.8 | 3,086.9 |

There are no gained or lost tasks. Common-task CPU changes by -0.48%,
which is neutral. Twenty common tasks move more than five percent, ten in
each direction, in this single comparison. The largest slowdown among
those twenty is 0.29 CPU seconds. These variations are not treated as
stable per-task changes.

## Main integration

After merging main 8c062ba8, a fresh baseline and candidate build use the
same frontend and model bitcode. A new screening preserves the erff gain:
11.17 to 4.35 wall seconds, peak 492 to 435 MB. Sin is 4.01 to 4.01
seconds and logf 2.08 to 1.99; both are neutral.

All 1,406 Vereda tests finish without failures after the merge, with the
same existing skip. All 6,537 imported tests pass again, with the same
3,477 skips. Both runs use 40 workers.

With the new baseline and candidate sharing identical model bitcode,
the --unwind 1 SMT dumps for 32_floppy, 33_s3_srvr_blast_04, 27_exStbFb
and 11_cars are byte-for-byte identical. The comparison uses each
fixture's existing RUN flags plus --dump-smt-only. This confirms that
these particular solver formulas retain their shape after integration.

An additional bounded IR inventory on this merged baseline completes
1,243 of the 1,263 ECA tasks and finds no floating-point PHIs in those
modules. Twenty inventory runs are inconclusive under its 20-second CPU,
60-second wall and 4-GiB address-space caps. This auxiliary scan is not
the full verification comparison: the completed ECA comparison above
includes all 1,263 tasks, on the explicitly recorded ff96d76d baseline.


Follow-up issues: #743.
