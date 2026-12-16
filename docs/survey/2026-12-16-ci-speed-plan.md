# Plan to speed up regression CI, 2026-12-16

Build once and split the complete regression list across four runners, each still
running four tests at once. This is the largest coverage-preserving opportunity:
the saved run's 21m44s test phase models at about 5m02s of test execution, before
runner setup, artifact transfer and scheduling overhead. A realistic planning
target is **13–16 minutes for the regression gate**, versus the measured 29m59s;
two runners offer a smaller first step, roughly 18–21 minutes. These are estimates
from one run, not measurements of an implemented workflow. Queueing could erase
the gain if the runners cannot start together.

This document is a plan only. No workflow, test, timeout, verifier or benchmark
behavior has been changed. All times below come from the green main run,
Tests run **49831059763**, on Ubuntu 24.04. They are not local verifier timings.
No network, new builds or verifier sweeps were needed.

## Baseline and method

Inputs: `.github/workflows/tests.yml`, `tests/run.py`, `tests/CMakeLists.txt`,
`CLAUDE.md`'s regression section, `vereda.py`, the dependency CMake files,
`tests/bench.py`, `tests/check_guard_mutation.py`, the saved `regression.log`, and
all **13,068** per-execution JSON records. The analysis joins each record to its
CTest name and RUN index, and joins that name to the current fixture's MODE.
Modes therefore describe the tree at that run; a fixture edited since the saved run
could change that classification. 

The log has start/finish records for **13,544** CTest executions. All 13,068 JSON
names match a logged execution. Implementation validation corrected the 476
without JSON to 379 fixture executions skipped for unsupported builtins, 96
explicitly registered C++/Python/shell checks outside `run.py`, and one name lost
to a dotted-directory stats collision. The writer truncated directory suffixes,
overwriting/misattributing two of these fixtures' records; those old timings
cannot be recovered reliably. See the [implementation survey](2026-12-16-ci-speed-implementation.md).
Include these checks in any shard plan: JSON alone is
not the complete test inventory. A timeout has `wall: null`; charge its logged
duration, never zero. The measured timeout duration also covers the harness's
output-limit stop classification; the saved successful log does not distinguish
that cause from the 300-second wall limit, but both observed durations are 300.06s.

Phase durations use adjacent step-start timestamps, including small step-boundary
overheads. CTest's own elapsed time is reported separately. Timestamps are UTC.

| Phase | Start → next phase | Elapsed |
|---|---|---:|
| Runner/action preparation and clone | 15:19:32.047 → 15:19:35.076 | 3.03s |
| Package update/install, including LLVM 23 | 15:19:35.076 → 15:21:16.814 | 101.74s |
| Configure, dependency download/extraction | 15:21:16.814 → 15:21:32.507 | 15.69s |
| Ninja build, including models and test executables | 15:21:32.507 → 15:24:32.442 | 179.94s |
| Guard-mutation check | 15:24:32.442 → 15:27:35.295 | 182.85s |
| Pack/upload binary and restore CTest cost cache | 15:27:35.295 → 15:27:40.437 | 5.14s |
| Test step, including startup/summary | 15:27:40.437 → 15:49:25.110 | 1304.67s |
| Save costs, upload stats, cleanup | 15:49:25.110 → 15:49:31.413 | 6.30s |
| Total visible job, excluding queue time | 15:19:32.047 → 15:49:31.413 | **1799.37s (29m59s)** |

Setup/configure is 117.43s; build is 179.94s. Guard mutation is another 182.85s,
not part of CTest. The check reports 20 mutations in 182.472s, with zero unnoticed
or invalid. Its execution includes an initial disposable build and repeated
mutation rebuilds. Dropping it would remove a check against wrong SUCCESSFUL
verdicts; retain it as a required gate.

Dependency detail:

* LLVM **23.1.8** is installed by apt; there is no LLVM source build or pinned
  release download in Configure. Its download/install cost is inside the 101.74s
  package step and cannot be separated exactly from the other packages here.
* camada download starts at 15:21:17.265; extraction starts at 15:21:23.003 and
  the next dependency starts at 15:21:23.663: about **6.40s** combined.
* mimalloc download starts at 15:21:23.663, extraction at 15:21:28.982, and LLVM
  discovery resumes at 15:21:30.569: about **6.91s**, including intervening
  configure work. Its source object is compiled during Ninja; that object's
  completion timestamp does not identify its individual build duration.
* The runner's rustc is accepted; no Rust toolchain download/install appears.
  Rust standard-library bitcode is built lazily during tests, cached beside the
  binary, and is **not a timed setup step**. There are 16 `.rs` executions with
  12.19s total recorded wall time. The first, `vereda/rust_heap_assert`, takes
  7.10s in CTest; the next slowest takes 1.68s. The cache generation has no separate
  log marker, so 7.10s is an upper bound on that first test's cold-cache component,
  not an extraction measurement. No standalone Rust cache saving can be claimed.

## Where test time goes

The sum of printed CTest durations is **4824.62 test-seconds (80m25s)**; it is
parallel work, not elapsed job time. Rounding each printed duration can affect
aggregates; the CTest label summary differs slightly. CTest reports **1304.06s**
elapsed. The 13,066 non-timeout JSON records sum to **3289.50s wall**, **75.116s
walk**, and **1197.544s solve**. Walk is absent in 2016 records and solve in 2222,
including timeouts; absent instrumentation is not measured zero. The difference
between wall and instrumented phases includes compilation, process startup,
library linking, output and other uninstrumented work; it is not all solver time.
CTest's 4541.38s for JSON-backed executions exceeds JSON wall plus 600.12s of
timeouts by about **651.76s**: wrapper startup, parsing/reporting and surrounding
work also matter across thousands of tiny tests.

| Classification | Executions | CTest test-seconds |
|---|---:|---:|
| CORE fixtures | 10,424 | 3252.04 |
| FUTURE fixtures | 2,878 | 877.01 |
| KNOWNBUG fixtures | 82 | 376.99 |
| THOROUGH fixtures | 64 | 53.88 |
| Explicit non-fixture checks | 96 | 264.70 |

The JSON verdict counts are 5433 FAILED, 4984 SUCCESSFUL, 867 UNKNOWN, 1782 ERROR,
and two TIMEOUT. An ERROR record is not itself evidence of a failed CTest: some
fixtures intentionally check rejected flags/input. In this run even 105 CORE
executions recorded ERROR while satisfying their output expectations. Preserve
those expectations as well as ordinary verification verdicts.

Median test duration is **0.17s**, p90 0.23s, p95 0.28s, p99 2.18s, p99.9 26.27s
(sorted observations, floor index). The slowest 50 use **1797.06s, 37.25%** of all
test time. The slowest **434 (3.20%)** account for half; **7331 (54.13%)** account
for 80%; **10189 (75.23%)** account for 90%. This is not a suite dominated entirely
by a handful of expensive tests: the many short executions collectively matter.

| Minimum duration | Count | Test-seconds | Share |
|---|---:|---:|---:|
| 1s | 224 | 2290.77 | 47.48% |
| 5s | 75 | 1952.47 | 40.47% |
| 10s | 37 | 1685.51 | 34.94% |
| 30s | 12 | 1252.58 | 25.96% |
| 60s | 6 | 1023.16 | 21.21% |

`vereda` accounts for 7024 executions / 2407.76s, `esbmc` 3590 / 1189.26s,
`esbmc-k-induction` 302 / 416.46s, `esbmc-nonz3` 16 / 166.26s, and
`esbmc-incremental-smt` 29 / 125.15s. Shard by execution cost, not suite count.

Peak reported verifier memory is **2733 MB**, on
`vereda/softsign_w32_r1_case_0_false@run2`; median is 46 MB, p95 57 MB and p99
110 MB among records with a peak. The workflow comment saying the largest peak
is below 2 GB is stale for this run. These are instrumented peaks, not whole-job
RSS or a bound on future tests. Keep the 4096 MB address-space limit and four
workers on each 16 GB runner. Raising concurrency on that runner is not justified
by the low median; four times the configured cap already leaves little nominal
space for the OS and harness.

### Timeouts and the idle tail

Only two executions record TIMEOUT, both reported skipped:

| Execution | Mode | Start | Finish | Duration |
|---|---|---|---|---:|
| `esbmc/github_939` | FUTURE | 15:43:22.646 | 15:48:22.708 | 300.06s |
| `esbmc-k-induction/is_pointer_invariant_list` | KNOWNBUG | 15:44:21.977 | 15:49:22.036 | 300.06s |

They consume **600.12 test-seconds (12.44%)**, not ten minutes of elapsed time.
There were **no observed CORE timeouts**. The current harness skips timeouts in
every mode, so a green job does not guarantee a checked CORE verdict in general.
The plan must not worsen that weakness: retain every CORE execution, require its
verdict/output checks, and treat a CORE run without a checked verdict as an
incomplete gate needing rerun or failure, rather than silently green.

The cached cost file was successfully restored from run 49795437801. It still
launched the two current 300s executions late. There are fewer than four active
tests for **187.21s accumulated across the run**, including dispatch gaps.
The last interval with four active tests ends at 15:47:17.567. Integrating start/finish
events gives 1109.87s at four active tests, 62.75s at three, 65.11s at two and
59.35s at one. All other tests finish at 15:47:17.678, leaving a **124.36s tail
containing only these timeouts**. About **92.5%** of the four-slot CTest capacity
is occupied using printed durations; the rest is idle/startup/dispatch overhead.

Replaying the observed launch order on four abstract workers takes **1283.38s**;
sorting current durations longest first takes **1206.16s**. Both omit dispatch
overhead. Thus a better cost schedule offers about **77s in the replay**, with
98s as the observed gap to the ideal four-worker work bound. Removing just the
two timeouts gives **1056.18s** in observed-order replay, a **227.20s** saving;
after perfect scheduling it saves only **150.03s**. Do not add both savings
as if independent. CTest can average historical costs and skipped tests need
careful handling; merely restoring the existing cost file is already implemented
and did not prevent this tail. Inspect its generated entries before choosing the
mechanism for explicit costs.

### Duplicate fixtures and RUN configurations

There are **2095** source fixtures with multiple RUN configurations. Their
**2991 extra executions** cost **930.82 test-seconds (19.29%)**. There are **zero
identical repeated RUN flag strings within a fixture**. For example the slow
`softsign_w32_r1_case_0_false` pair is two configurations, not an established
duplicate. Keep every CORE RUN index.

Hashing complete source bytes plus RUN flags, auxiliary file contents and
working-directory identity finds **no exact duplicates**. Removing only imported
provenance and harness directive lines from the source body, then separately
requiring equal effective RUN flags, expectations, mode, recorded verdict,
unsupported-builtin state and auxiliary/CWD metadata finds **110 candidate groups
with 124 excess executions**, totaling **23.23s**. Of those, 88 are CORE (16.63s),
35 FUTURE (6.28s), and one KNOWNBUG (0.32s). This is a conservative comparison
of visible inputs, not proof of equivalence: includes, properties, source names,
`__FILE__`, locations/witnesses and other path-dependent behavior still need review.

`esbmc-parallel-solving` is only **10 executions / 1.98s**. The comparison finds
one matching pair with `esbmc-unix`: `05_pfscan-1.0_01`, both KNOWNBUG with
`--incremental-bmc --max-k-step 1` (0.33s and 0.32s). It does not establish that
the other nine are interchangeable. Other candidates include `esbmc/github_2377`
versus `github_2377_2` and imported simplifier variants whose translated flags
are now equal. Removing an entire suite based on its name would be unjustified.

## Ranked changes

Savings are wall-clock estimates against this run unless specified. They overlap;
do not sum them. Sizes: S = roughly one focused day; M = a few days; L = roughly
a week including validation. Timing ranges are planning assumptions, not measured
cache-hit or larger-runner results.

| Rank | Concrete change | Expected saving | Risk to regression/wrong-verdict detection | Size |
|---:|---|---|---|---|
| 1 | Build once; run the complete inventory on 2, then 4 balanced matrix runners at `-j4` each | About 9–12m with 2 runners or 14–17m with 4; detailed budget below | Low if manifest coverage, artifact identity and all gates are enforced; omissions could hide any regression | L |
| 2 | Generate explicit scheduling costs from main stats, using logged duration or the configured cap for TIMEOUT; give new tests conservative costs | About 1–1.5m on the current single runner; little additional gain after balanced sharding | Low: changes order only; bad/missing stats must change ordering, never inclusion | S–M |
| 3 | Enable persistent ccache for ordinary compilation and the guard-mutation builds | Budget 1–2m on warm similar changes; hard ordinary-build ceiling 179.94s, mutation benefit unmeasured | Low with compiler/content/flag-aware cache keys; stale objects or unsafe cache settings can test the wrong binary | M |
| 4 | Use a versioned runner/container image with LLVM 23 and system packages preinstalled | Budget 60–90s from the 101.74s package phase, less image pull/start overhead | Low if versions/checksums are explicit and image refresh remains tested; toolchain drift can change verdicts | M |
| 5 | Run guard mutations in a separate required job alongside the regression test jobs | Up to 182.85s of critical-path overlap when test work remains longer, minus duplicate setup/transfer/queue time | Low only if the aggregate gate and bench wait for it; omitting it loses false-proof detection | M |
| 6 | Evaluate an 8-core/32 GB or 16-core/64 GB runner, still reserving roughly 4 GB per concurrent test | Ideal CTest reduction 11m41s at 8 workers or 16m43s at 16; budget 10–16m pending measurement | Low with unchanged limits and all tests; resource pressure/timeouts could otherwise turn coverage into skips | S–M plus recurring spend |
| 7 | Explicitly move only the two named FUTURE/KNOWNBUG timeout executions to required monitored nightly coverage | About 3–4m now; about 2.5m after good four-way scheduling, 38s at 16 workers | Gives up per-PR detection of fixes or changed behavior for these two; all CORE checks remain per PR | S–M |
| 8 | Cache downloaded camada/mimalloc trees using their pinned archive hashes | Gross ceiling about 13s of Configure; budget 0–10s net after restore/save | Low if content hashes/toolchain/ABI are checked and misses rebuild normally | S |
| 9 | Deduplicate reviewed imported inputs through canonical executions and explicit per-name expectation checks | About 6s ideal four-way time for all 124 candidates, before review exclusions | Medium: path effects or different properties could hide wrong verdicts; retain alias checks for every CORE name | M |
| 10 | Cache or prewarm Rust std bitcode under a complete toolchain/frontend key | 0–7s gross in this run; transfer/prewarm can cost more than it saves | Medium if stale library bodies are reused: this can affect correctness, not only speed | S–M |

For rank 1, use longest-processing-time placement of individual CTest names into
four-worker runner buckets, retaining RUN suffixes. In the offline model, greedy
placement onto 8 worker lanes yields **603.08s** maximum lane load; onto 16 yields
**301.54s**. Group those lanes into 2 or 4 runner manifests and execute each
manifest longest first. These are lower-overhead models with fixed measured
durations, not forecasts of CPU scaling. A useful job budget with unchanged
setup and serialized guard checking is about **8m08s before tests**, plus **10m03s
or 5m02s** test work, plus **roughly 1–3m** incremental shard dependency setup,
artifact transfer, configuration and dispatch. That gives the 18–21m / 13–16m
targets. This assumes artifact reuse avoids rebuilding on each shard; measure
transfer volume and runner queue delay before adopting four runners.

The current `vereda` artifact contains only the verifier and two model files.
It cannot run the full suite: shards also need all 96 explicit checks, their
compiled helper executables, frontend/compiler path files and complete CTest
registration. Plan an artifact containing all required build outputs and a
registration manifest, with source/build path remapping or a verified identical
source layout. A small registration-only CMake configure currently excludes
the explicit checks behind `if(TARGET libvereda)`; that shortcut alone would
silently omit them. Do not turn a passing partial suite into the aggregate result.
Install runtime/frontend dependencies on shards; no LLVM development libraries
are needed there unless the packed checks actually require them.

Record the merge SHA, compiler versions, dependency hashes and artifact digest.
Use exact name lists, with a check that their union equals the configured full
CTest inventory, their intersections are empty, and every configured CORE RUN
appears exactly once. New names get a default estimate and must still run. Cost
input from main is scheduling advice only; fall back to a deterministic complete
partition when unavailable. Report every shard's expected/executed/skipped counts
and reject missing artifacts/results. Save one merged main cost/stats artifact,
not competing partial caches with the same key. Keep the existing `regression`
required-check name as an aggregate that fails for missing, cancelled or failed
shards and guard checks. Cost caches must not be a prerequisite for correctness.

At four shards, test execution uses roughly the same total CPU work but more
runner-minutes for repeated setup and idle capacity; this buys latency, not
necessarily cost reduction. Ensure available concurrency alongside other CI
jobs. Overlap guard mutation only on another adequately provisioned runner;
backgrounding it with four verifier tests on the current runner invites CPU and
memory contention. Its existing script already uses a private ccache when
installed, but that private directory is not persisted by this workflow. Make
the cache reusable across runs without weakening isolated mutant rebuilds.

For rank 3, prefer ccache over restoring an opaque whole build tree. Key by OS,
architecture, exact compiler/LLVM, dependency hashes and build options, with
safe content-aware reuse across source revisions. Keep dependency validation and
fresh configure/Ninja dependency tracking; no cache of verifier answers, no
timestamp-only or unsafe sloppiness shortcuts. Check cold misses as well as hits.
For rank 4, LLVM is already a prebuilt apt package: replacing a nonexistent LLVM
source build cannot save time. A pinned dependency image is useful only when
its download/launch is cheaper than apt. A cached LLVM release may differ from
the apt build, including link/LTO behavior; benchmark and validate it separately.

For rank 7, use an explicit reviewed execution-name list with unchanged nightly
limits, never an automatic “slow last time, omit this time” rule. Keep all other
FUTURE/KNOWNBUG runs: their recorded verdict transitions catch both regressions
and fixes. A nightly timeout is still incomplete, not evidence of a correct
verdict; report it clearly. This optional coverage tradeoff is unnecessary to
reach the main target through sharding.

Rust cache identity should include exact rustc/sysroot contents, target, LLVM
tools and the frontend extraction logic/`RUST_STD_SKIP`. The existing local cache
key includes compiler path/version only. Prewarming avoids simultaneous cold
extractions but adds serialized work; measure net latency before prioritizing it.

## Options to decline or limit

* **Move very slow CORE tests to nightly:** decline. The three slowest CORE tests
  alone total 355.87 test-seconds; skipping them would forfeit per-PR checks for
  `esbmc-nonz3/33_s3_srvr_blast_04`,
  `esbmc-incremental-smt/incremental-26`, and `esbmc/32_floppy`. A lower timeout
  would likewise convert a currently checked FAILED verdict into a skipped run.
  Do not change CORE bounds, properties, limits or verdict expectations for speed.
* **Run only affected suites on arbitrary source changes:** decline. Shared
  frontend, models, walker and solver code affect imported suites too; a directory
  mapping is not a dependency proof. It would give up every omitted CORE verdict.
* **Skip docs-only work:** already implemented, including docs-only pushes after
  a successful PR head, with conservative fallbacks for incomplete API file lists.
  Incremental saving from proposing the same filter is **zero**. It already gives
  up a fresh execution on those docs-only heads, reusing code-identical evidence.
* **Skip unchanged suites for test-only changes:** decline under the strict
  every-CORE-per-PR requirement. A safe narrower optimization is reuse of the
  exact code-identical compiled artifacts, followed by fresh registration and
  execution of **all** CORE configurations, including added/changed tests. That
  might save up to the 180s ordinary build, less transfer/validation, but requires
  a complete build-input fingerprint and falls back to rebuilding on doubt.
* **Move all FUTURE/KNOWNBUG tests to nightly:** not recommended. Their combined
  1254.00s represents about 5m14s ideal four-way work, including the two timeouts,
  but dropping 2960 transition checks is much broader than the measured timeout
  problem. Moving all THOROUGH tests would save only 13.47s ideal wall time while
  losing 64 per-PR checks. Keep explicit non-fixture checks too.
* **Increase `-j4` on the same four-core/16 GB machine:** decline as the default.
  Extra workers can contend and hit resource limits; the evidence is
  insufficient to predict a saving. Larger runners or independent shards provide
  additional capacity without reducing each test's allowance.

## Bench dependency and acceptance criteria

`bench` starts only after regression succeeds. It already reuses the packed head
and main binaries and main stats when present; without them it may build the base
and run its entire suite. The workflow allows waiting up to 40 minutes for main
and has a 150-minute bench timeout. No bench log was available, so its actual
latency, cache-miss rate and rerun work are **not measured here**. The saved main
run has no PR bench job. Regression savings move bench's start earlier; they do
not guarantee the same reduction in total PR time if base numbers remain pending.
Retain the current delayed start to avoid starving regression of runner slots.

Merge all shard stats before screening, preserve head/base test-name and RUN-index
identity, and keep the full main baseline available so bench does not accidentally
fall back to a full base build/suite. Do not compare shard-to-shard wall times as
proof of a performance regression; keep the side-by-side reruns in `bench.py`.
For intentionally nightly-only cases, define whether nightly baselines feed bench
and ensure new/changed configurations cannot disappear through missing stats.
Keep nightly-only results separate from proof that a PR's gate completed.

Adopt changes in reviewable stages: establish a complete inventory/results check;
then fix costs and enable warm build caches; trial two shards; increase to four
only when their measured latency and queue behavior justify it. For each stage,
record end-to-end and phase times, cold/warm cache size and transfer time, runner
minutes, maximum concurrent memory, executed CORE name/RUN sets and verdicts,
and skipped/timeout counts. Verify exact equality with the original complete
inventory and expectations, exercise new-test and cache-miss paths, and deliberately
fail a shard to establish that the aggregate required gate fails. Validate guard
mutations still catch all 20 mutations. None of these validation trials has been
run for this documentation-only deliverable.

## Slowest 50 executions

Seconds are logged CTest durations, including harness overhead. Walk/solve are
instrumented JSON seconds and peak is reported MB; missing values are dashes.
“Explicit”
means a check registered directly in CMake rather than a MODE fixture. A dash
means it does not produce the per-test JSON verdict; it does not mean unchecked.

| # | Execution | Seconds | Mode | Recorded verdict | Walk s | Solve s | Peak MB |
|---:|---|---:|---|---|---:|---:|---:|
| 1 | `esbmc/github_939` | 300.06 | FUTURE | TIMEOUT | — | — | — |
| 2 | `esbmc-k-induction/is_pointer_invariant_list` | 300.06 | KNOWNBUG | TIMEOUT | — | — | — |
| 3 | `esbmc-nonz3/33_s3_srvr_blast_04` | 161.88 | CORE | FAILED | 0.773 | 160.535 | 889 |
| 4 | `esbmc-incremental-smt/incremental-26` | 119.72 | CORE | FAILED | 0.403 | 91.656 | 1115 |
| 5 | `esbmc/32_floppy` | 74.27 | CORE | FAILED | 2.042 | 71.077 | 2111 |
| 6 | `vereda/libm_fold` | 67.17 | Explicit | — | — | — | — |
| 7 | `esbmc/github_223` | 47.56 | FUTURE | FAILED | 0.050 | 47.279 | 563 |
| 8 | `vereda/softsign_w32_r1_case_0_false@run2` | 45.91 | CORE | FAILED | 0.230 | 37.643 | 2733 |
| 9 | `vereda/softsign_w32_r1_case_0_false` | 36.51 | CORE | FAILED | 0.359 | 33.340 | 1555 |
| 10 | `vereda/difference_symbolic_false@run2` | 34.42 | CORE | FAILED | 0.000 | 34.082 | 68 |
| 11 | `vereda/return_address@run2` | 33.66 | CORE | SUCCESSFUL | 0.002 | 33.452 | 130 |
| 12 | `esbmc-k-induction/sum02` | 31.36 | KNOWNBUG | UNKNOWN | 0.398 | 8.201 | 242 |
| 13 | `vereda/softsign_w32_r1_case_0_safe@run2` | 29.72 | CORE | SUCCESSFUL | 0.225 | 20.856 | 1908 |
| 14 | `vereda/difference_symbolic_false` | 29.40 | CORE | FAILED | 0.000 | 28.880 | 67 |
| 15 | `vereda/incremental_resume_preprocessing` | 26.27 | CORE | SUCCESSFUL | 0.003 | 25.860 | 65 |
| 16 | `esbmc-bitwuzla/ieee_rem_fmod_sign_fail` | 24.90 | CORE | FAILED | 0.001 | 24.641 | 406 |
| 17 | `vereda/incremental_solver_preprocessing` | 22.55 | CORE | SUCCESSFUL | 0.003 | 22.318 | 64 |
| 18 | `vereda/sc_native` | 20.40 | Explicit | — | — | — | — |
| 19 | `vereda/incremental_resume_nested_deep@run3` | 20.00 | CORE | SUCCESSFUL | 3.433 | 16.063 | 640 |
| 20 | `vereda/softsign_w32_r1_case_0_safe` | 17.57 | CORE | SUCCESSFUL | 0.270 | 15.102 | 1051 |
| 21 | `esbmc/github_1336` | 16.92 | CORE | UNKNOWN | 0.457 | 16.154 | 262 |
| 22 | `esbmc/deep_binary_chain_pass` | 16.53 | THOROUGH | SUCCESSFUL | 0.000 | 0.000 | 61 |
| 23 | `esbmc/deep_binary_chain_fail` | 16.17 | THOROUGH | FAILED | 0.005 | 0.001 | 64 |
| 24 | `esbmc-unix2/26_exStbKey` | 15.69 | KNOWNBUG | FAILED | 0.117 | 15.338 | 739 |
| 25 | `vereda/source_invariants` | 15.51 | Explicit | — | — | — | — |
| 26 | `vereda/incremental_resume_call_chain@run3` | 15.33 | CORE | SUCCESSFUL | 4.187 | 10.783 | 166 |
| 27 | `vereda/lib_expf_false` | 14.96 | CORE | FAILED | 0.001 | 33.767 | 266 |
| 28 | `vereda/lib_sinf_false` | 14.95 | CORE | FAILED | 0.001 | 21.460 | 211 |
| 29 | `esbmc/11_cars` | 14.26 | CORE | SUCCESSFUL | 0.015 | 14.067 | 86 |
| 30 | `esbmc/github_253` | 14.06 | CORE | UNKNOWN | 0.016 | 13.835 | 548 |
| 31 | `vereda/check_flags` | 13.78 | Explicit | — | — | — | — |
| 32 | `vereda/witness_input_64` | 13.08 | Explicit | — | — | — | — |
| 33 | `vereda/kinduction_nested_relational_safe@run2` | 13.02 | CORE | SUCCESSFUL | 0.155 | 11.226 | 278 |
| 34 | `vereda/kinduction_nested_relational_safe` | 13.01 | CORE | SUCCESSFUL | 0.144 | 11.181 | 267 |
| 35 | `vereda/witness_input_32` | 12.75 | Explicit | — | — | — | — |
| 36 | `esbmc-k-induction/pointer_write_store_through_top` | 11.36 | CORE | SUCCESSFUL | 0.001 | 1.094 | 118 |
| 37 | `vereda/memory_addresses` | 10.74 | Explicit | — | — | — | — |
| 38 | `esbmc/github_10774_symbolic_fixedbv` | 9.70 | CORE | SUCCESSFUL | 0.003 | 9.512 | 148 |
| 39 | `vereda/termination_helper_chain` | 9.67 | FUTURE | FAILED | 7.116 | 0.001 | 46 |
| 40 | `vereda/termination_helper_chain@run2` | 9.17 | FUTURE | FAILED | 6.757 | 0.001 | 48 |
| 41 | `vereda/test_configurations` | 9.09 | Explicit | — | — | — | — |
| 42 | `vereda/fmod_nondet` | 8.78 | CORE | SUCCESSFUL | 0.001 | 8.540 | 81 |
| 43 | `vereda/lib_getaddrinfo` | 8.45 | CORE | SUCCESSFUL | 0.011 | 8.254 | 215 |
| 44 | `vereda/sc_sync_atomic_nested_safe` | 8.40 | CORE | SUCCESSFUL | 0.003 | 8.205 | 229 |
| 45 | `vereda/constant_chains_bitwise` | 8.28 | Explicit | — | — | — | — |
| 46 | `vereda/out_of_memory` | 8.15 | Explicit | — | — | — | — |
| 47 | `esbmc-k-induction-parallel/check_if` | 8.09 | KNOWNBUG | UNKNOWN | 0.057 | 7.767 | 181 |
| 48 | `vereda/difference_conditional_classes_safe` | 8.00 | CORE | SUCCESSFUL | 0.000 | 0.304 | 64 |
| 49 | `vereda/difference_conditional_classes_safe@run2` | 7.90 | CORE | SUCCESSFUL | 0.000 | 0.321 | 61 |
| 50 | `esbmc-k-induction/check_if` | 7.87 | KNOWNBUG | UNKNOWN | 0.040 | 7.442 | 140 |

Aggregations use the complete run; simulations schedule fixed durations on abstract workers and exclude machine
speed changes, runner queues and artifact transfer. Savings that require those
effects remain explicitly unverified.

Follow-up issues: none
