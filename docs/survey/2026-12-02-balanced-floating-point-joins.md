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
infinities and signed zeros.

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
zeros, infinities, a NaN result and a failing counterpart. The final
production binary is byte-identical to the one used by these suites.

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

The full comparison is running. Results will be added before the PR is
marked ready.

Related work: #743.
