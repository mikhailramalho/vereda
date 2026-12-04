# Process peak memory on allocation failure

Issue: #885. Base: `51ac772235f7726943a95b81a5788d7b55195367`.

The allocation-failure handler exits directly with code 6, so it bypasses
ordinary completion reporting. It previously printed only
`vereda: out of memory`, leaving no process memory measurement when failure
preceded the walk or solve timing lines.

The handler now queries `getrusage(RUSAGE_SELF)` and appends the peak in whole
MiB to its existing diagnostic. The report uses a fixed stack buffer and
manual decimal conversion. The buffer reserves three decimal digits per
byte of `long`, enough for any unsigned value of that width. It uses neither
`std::string` nor stdio formatting or buffering, and writes directly to stderr
with retries for interrupted and short writes. The existing stdout flush,
error message and exit code remain. The report stays out of stdout even in
IR/SMT dump modes. If `getrusage` fails, the diagnostic still prints without
inventing a measurement. A failed stderr write remains best effort.

This branch starts directly from main and changes no normal timing or
`util::peakMemory()` formatting. Main does not yet read the new final peak
line: statistics consumption depends on PR #891. This change independently
provides the raw allocation-failure report, without copying that PR's reader
or ordinary-completion changes. Merge #891 first when the combined statistics
behavior is wanted.

## Regression design

The existing OOM integration regression compiles its input before applying
`RLIMIT_AS` to the verifier. It runs the real allocation-heavy walk at limits
from 200 through 360 MiB. Every allocation failure must retain code 6 and the
existing diagnostic, emit exactly one positive peak on stderr no larger than
its configured address-space limit, and leave stdout free of the new line.
The test reads the verifier's own report; it does not use the inherited
`RUSAGE_CHILDREN` maximum, which could belong to clang or an earlier run.

The first failure that occurs before the walk finishes is repeated with
`--dump-smt-only`. Dumping happens after the walk, so that run must still
fail with the same diagnostics and keep the peak out of stdout. The test
requires at least one such controlled failure. A run that fits the configured
limit may still finish normally, as before.

## Validation

All builds and validation ran locally on CPUs 30-39, using LLVM 23.1.6,
camada 0.27 and the existing mimalloc configuration. The baseline driver was
rebuilt from this exact main revision against unchanged libraries and models;
the head source was restored and rebuilt before any validation began. Both
binaries and their sources then stayed frozen. No measurements from #882 are
reused for this change.

The extended OOM regression passes on head. It fails on the exact-main
baseline at its first 200 MiB limit: code 6 and the original diagnostic are
present, but the peak line is absent. A separate archived 200 MiB probe of
both ordinary and dump-only modes confirms those same baseline results and
reports 93 MiB and 94 MiB respectively on head, always on stderr. These are
the verifier's own reported peaks, not child-process accounting.

`taskset -c 30-39 ctest --test-dir build -L vereda -j8 --output-on-failure`
passed all 1,656 tests in 114.16 seconds, with one existing skip
(`vereda/path_facts_late_branch`).

Four fresh base/head SMT comparisons were byte-for-byte identical, without
normalization: `loop_nested` (59 bytes), `deref_null_safe` (488 bytes),
`float_arith` (3,166 bytes), and historical fixture
`combinations/gcd_2+newton_3_7` at unwind 5 (9,114 bytes). This checks that
ordinary formula construction is unchanged by the failure-reporting edit.

A fresh historical 18-case performance screen ran only after correctness
checks, using three workers on CPUs 30-32, alternating
base/head order, a 200-second cap and 6 GB address-space limit. The fixtures
are frozen at SV-Benchmarks commit
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`, verified from the bare fixture
repository. Upstream fixture semantics are unrelated to this failure-report
change. Other agents use disjoint CPU ranges on this host; shared caches and
memory remain uncontrolled, so these timings are diagnostic.

All 18 pairs completed with matching verdicts and no censored runs. None
crossed the benchmark regression thresholds: head above 1.5 times base and
at least 2 seconds or 200 MiB higher. The largest completed head/base wall
ratio was 1.112; the largest external peak-RSS ratio was
1.086. These shared-host results support no per-task speedup claim.

| Case | Base s | Head s | Base MiB | Head MiB | Verdict |
| ---: | ---: | ---: | ---: | ---: | --- |
| 1 | 164.38 | 140.85 | 789.8 | 796.2 | FAILED |
| 2 | 93.09 | 100.10 | 795.1 | 799.3 | FAILED |
| 3 | 101.40 | 94.90 | 764.9 | 765.0 | FAILED |
| 4 | 112.11 | 106.50 | 798.2 | 812.7 | FAILED |
| 5 | 132.73 | 128.03 | 295.7 | 275.4 | SUCCESSFUL |
| 6 | 120.42 | 113.11 | 312.6 | 311.4 | SUCCESSFUL |
| 7 | 114.62 | 109.41 | 236.4 | 236.9 | FAILED |
| 8 | 110.91 | 115.82 | 889.7 | 870.2 | FAILED |
| 9 | 1.61 | 1.61 | 137.6 | 138.4 | SUCCESSFUL |
| 10 | 1.11 | 1.11 | 129.4 | 129.3 | SUCCESSFUL |
| 11 | 121.22 | 118.72 | 253.2 | 275.0 | FAILED |
| 12 | 116.52 | 117.32 | 492.7 | 532.0 | FAILED |
| 13 | 106.80 | 118.82 | 692.7 | 677.4 | FAILED |
| 14 | 124.13 | 120.22 | 398.4 | 364.7 | FAILED |
| 15 | 90.79 | 90.70 | 311.8 | 309.2 | SUCCESSFUL |
| 16 | 8.92 | 8.72 | 133.0 | 140.6 | SUCCESSFUL |
| 17 | 102.61 | 92.19 | 747.4 | 733.3 | SUCCESSFUL |
| 18 | 104.71 | 106.41 | 491.9 | 489.9 | SUCCESSFUL |

Case identifiers follow the historical fixture manifest:

1. `combinations/Problem05_label40+token_ring.02.cil-1`
2. `combinations/Problem05_label41+token_ring.01.cil-1`
3. `combinations/Problem05_label44+token_ring.02.cil-1`
4. `combinations/Problem05_label47+token_ring.01.cil-1`
5. `combinations/gcd_1+newton_2_5`
6. `combinations/gcd_1+newton_3_5`
7. `combinations/gcd_2+newton_3_7`
8. `floats-nonlinear/coral-benchmark20`
9. `hardness/hardness_kloop_100_1loop_file-46`
10. `hardness/hardness_kloop_50_1loop_file-76`
11. `hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl`
12. `neural-networks/log_5_unsafe.c-amalgamation`
13. `neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation`
14. `neural-networks/softmax_7_unsafe.c-amalgamation`
15. `seq-pthread/cs_fib_longer-1`
16. `hardness/hardness_kloop_100_1loop_file-172`
17. `nla-digbench-scaling/fermat1-ll_valuebound20`
18. `uthash-2.0.2/uthash_SFH_test9-2`

Signal-killed processes cannot self-report; external accounting remains a
separate concern.

Follow-up issues: #173 (external accounting for killed runs).
