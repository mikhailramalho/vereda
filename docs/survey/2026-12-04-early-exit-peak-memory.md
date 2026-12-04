# Peak memory for runs that stop before walking

Issue: #882. Base: `51ac772235f7726943a95b81a5788d7b55195367`.

The timing reader previously extracted resident-memory peaks only from walk and
solve lines. The termination and no-overflow shortcuts and errors during IR
preparation print neither. A missing measurement then prevented the benchmark
comparison from checking memory growth.

The driver now emits `Peak memory: N MB` through `finish()`, including ordinary
returns from `run()` and the outer unsupported-operation handler. The report
uses `RUSAGE_SELF`, so compiler children and previous tests cannot contaminate
it. A single-report guard covers ASan builds that return from an inner
`finish()` through `main()`. Both statistics consumers use
`tests/run.py:numbers()`, which takes the maximum of final and historical
walk/solve measurements. Older binaries therefore remain usable as comparison
bases. Incremental walk/solve times still add up.

Stdout-only IR and SMT dumps intentionally omit the new line. Their existing
progress preamble is unchanged. The integration test verifies that neither dump
contains the statistic, clang parses the IR body, and the SMT dump contains a
check-sat command. CLI help/version exits, allocation failures and signal-killed
runs do not go through the normal completion report. Allocation failures need an
allocation-free report because `util::peakMemory()` constructs a string; killed
runs require external accounting.

## Correctness

The new integration regression fails on the exact main baseline at the first
termination shortcut because its peak line is missing. It passes on head for
termination, no-overflow, missing entry, malformed IR and normal verification,
checking exactly one positive memory measurement and the expected
status/verdict. Reader regressions cover historical output, a final-only
measurement, absent statistics and a final peak above walk/solve peaks.

`taskset -c 33-39 ctest --test-dir build -L vereda -j7 --output-on-failure`
passed all 1,657 tests in 190.39 seconds, with one existing skip
(`vereda/path_facts_late_branch`). Its elapsed time is diagnostic: an unintended
benchmark process tree was still running on other cores during this suite. After
adding the dump assertions, the two focused tests passed again. An actual
`REGRESS_STATS` run of `vereda/property_overflow_folded` recorded `walk: null`,
`solve: null`, `peak: 33`, `verdict: SUCCESSFUL`; this was the missing
measurement in #882.

## Performance setup

Both binaries use the same LLVM 23.1.6, camada and mimalloc configuration. The
base driver was rebuilt from `git show HEAD:src/driver/main.cpp` against the
unchanged libraries and models from this exact revision. No library/model source
or build flag differs; only the driver source changed. The saved head source and
binary were restored before validation, and source/binaries remained frozen
throughout tests and measurements. Shared artifact hashes are retained locally.

The historical 18 fixtures are frozen at SV-Benchmarks commit
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25` (2026-11-05), confirmed directly from
the bare fixture repository. No fixture/upstream semantic change is relevant to
this output/statistics fix. The paired harness uses three workers on CPUs 30-32,
alternates base/head order, limits each execution to 200 seconds and 6 GB
address space, and records wall/CPU time and external peak RSS. All work ran on
this host. Other agents occupied disjoint core ranges; shared caches and memory
still make these local timings diagnostic. Two preliminary datasets were
excluded because benchmark processes overlapped other work from this task. The
reported run started after those processes and all correctness checks completed.

All 18 pairs completed within the cap with matching verdicts. None crossed the
benchmark regression thresholds (head above 1.5 times base and at least 2
seconds or 200 MiB higher). Case 8 crossed the same time threshold in the
improvement direction, but no speedup is claimed: execution order and host load
were uncontrolled, and the parent observed order effects in parallel work. No
follow-up timing repeats were launched without parent coordination.

| Case | Base s | Head s | Base MiB | Head MiB | Verdict |
| ---: | ---: | ---: | ---: | ---: | --- |
| 1 | 134.04 | 114.81 | 757.0 | 794.1 | FAILED |
| 2 | 109.01 | 125.84 | 788.5 | 770.6 | FAILED |
| 3 | 129.04 | 109.11 | 761.3 | 772.0 | FAILED |
| 4 | 144.45 | 108.20 | 779.3 | 815.5 | FAILED |
| 5 | 118.62 | 146.56 | 313.1 | 308.5 | SUCCESSFUL |
| 6 | 143.95 | 110.61 | 304.9 | 302.6 | SUCCESSFUL |
| 7 | 109.61 | 163.57 | 236.7 | 235.9 | FAILED |
| 8 | 171.48 | 112.01 | 818.4 | 869.4 | FAILED |
| 9 | 1.61 | 1.61 | 137.5 | 138.2 | SUCCESSFUL |
| 10 | 1.21 | 1.21 | 129.2 | 128.7 | SUCCESSFUL |
| 11 | 131.34 | 178.09 | 274.4 | 273.5 | FAILED |
| 12 | 123.12 | 174.59 | 494.1 | 494.8 | FAILED |
| 13 | 169.18 | 140.25 | 687.5 | 683.5 | FAILED |
| 14 | 119.92 | 154.47 | 397.9 | 394.0 | FAILED |
| 15 | 118.33 | 112.62 | 309.3 | 311.2 | SUCCESSFUL |
| 16 | 8.42 | 8.52 | 132.9 | 142.0 | SUCCESSFUL |
| 17 | 133.75 | 124.94 | 733.6 | 733.0 | SUCCESSFUL |
| 18 | 115.32 | 112.41 | 499.5 | 491.8 | SUCCESSFUL |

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

An additional formula comparison used byte-for-byte identical SMT dump files
from both binaries, with no normalization needed. `loop_nested` produced 59
bytes, `deref_null_safe` 488 bytes, `float_arith` 3,166 bytes, and the
historical `combinations/gcd_2+newton_3_7` fixture at unwind 5 produced 9,114
bytes (SHA-256
`e77dca7224e9c99a3a465644e04f0b0c88f434cfe5358e748ab58a64c66a242d`). This
supports the expected absence of formula changes from final reporting.

Follow-up issues: #885 (allocation-failure peak report), #173 (external
accounting for killed runs).
