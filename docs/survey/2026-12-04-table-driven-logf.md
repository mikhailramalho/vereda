# Table-driven logf (#906)

The old `logf` model converted its argument to double and called fdlibm's
`log_d`/`log_tail`, including a double division. The candidate uses the
same 16-interval reduction and degree-four polynomial as glibc's generic
`logf`, with the interval data selected by balanced constant choices.
`log1pf` and the other library models are unchanged.

## Algorithm and provenance

For a positive finite argument, normalize a subnormal by multiplying by
`2^23` and adjusting its exponent bits. Split `x = 2^k z` with `z` in
`[0x1.66p-1, 0x1.66p+0)`, and select one of 16 intervals from the high
fraction bits. Its reciprocal and logarithm give `r = z/c - 1` and
`y0 = log(c) + k*ln2`; the fourth-degree polynomial approximates
`log1p(r) + y0`, in double with contraction disabled, rounded to float.
`logf(1)` returns positive zero explicitly, including under downward
rounding. The existing NaN, negative, signed-zero and infinity cases stay.
The unused `log_d` helper is removed; `log_tail` still serves `log1pf`.

The reduction, coefficients and table are adapted from Arm's
[optimized-routines repository][arm], `math/logf.c` and
`math/logf_data.c`, commit
`04884bd04eac4b251da4026900010ea7d8850edc`. Their MIT copyright and
permission notice is preserved beside the adapted code. glibc uses this
algorithm in `sysdeps/ieee754/flt-32/e_logf.c` and `e_logf_data.c`.
The prepared IR for historical task 12 has 14 multiplications, 14
additions and one division in the old logf/helper bodies, versus seven
multiplications, seven additions and no division in the new body. One of
the new multiplications is the float subnormal normalization; six are
double. These are static IR counts, not an execution cost prediction.

[arm]: https://github.com/ARM-software/optimized-routines/tree/04884bd/math

## Native result comparison

The native oracle is the system glibc 2.42-0ubuntu3.1 `logf`, reached through
`logf@plt` with compiler builtins disabled. The candidate function and
constant selectors are extracted from `models/math.c`, with only the name
changed to `model_logf`. It is compiled separately from the oracle in
`tests/logf_native.c`. NaNs compare by classification; every other result
compares all 32 bits, including the sign of zero. No errno, exception-flag
or NaN-payload equivalence is claimed.

The final integer candidate passed an exhaustive sweep of all `2^32`
float bit patterns on both ILP32 and LP64, with no non-NaN bit differences.
ILP32 candidate code uses
SSE double arithmetic (`-msse2 -mfpmath=sse`), matching the model's double
operations rather than introducing x87 excess precision. Both builds use
`-ffp-contract=off -fno-builtin`; the default rounding mode is nearest.
A sample of 1,048,576 patterns at stride 4093 plus 13 special/end-point
patterns also had no differences in each of the four rounding modes on
either target. The old model differed on 99 nearest, 112 downward, 111
upward and 111 toward-zero sampled inputs on each target.

The final rerun using the committed native checker completed all 24
executions without a difference: eight disjoint exhaustive shards per
target, then four rounding-mode samples per target. Each exhaustive shard
covers exactly `2^29` patterns; their union is all `2^32` patterns.

## Rejected floating representation

An initial port reused one union for both integer exponent adjustment and
float input. LLVM promoted its branch merge to a float PHI, then bitcast
that PHI back to integer for the reduction. For input bits `0x00200300`,
the temporary adjusted bits are `0xff801800`, a NaN-shaped integer value.
Those bits have to remain integers: the native-FP backend abstracts a
NaN's payload bits, as described in #617, and a floating merge can lose
the exponent payload. Native execution preserved them, so even an
exhaustive native comparison did not detect the verifier-specific problem.
The neural task `log_1_safe` exposed a false counterexample: native glibc
gives negative result bits `0xc2b171e8`, while the rejected symbolic model
could give a positive result. A concrete-only input folded correctly.

The final port follows Arm's original integer `ix` throughout exponent
adjustment. Its PHI is integer; float unions occur only at real input,
normalization and reduced-argument boundaries. No encoder policy changes.
The regression mixes the subnormal witness with normal `0.5f` so both
normalization paths reach the merge. It fails the rejected representation
at both pointer widths, passes exact main and the corrected port, and
passes the rejected representation under `--fp2bv`. This distinguishes the
NaN-payload abstraction from signed-exponent or table-data mistakes.
Issue #661 is a related conversion-provenance optimization gap; #617
tracks the applicable native-FP NaN-bit semantics. Both remain separate.

The first measurement screen is discarded after this correction. It also
hit ENOSPC while flushing its CSV and truncated one baseline stdout log;
those incomplete artifacts are not treated as completed measurements.
All replacement artifacts and temporary frontend files use the home
filesystem, with ample free space, rather than the full tmpfs.

## Regression checks

The new exact-result fixture covers 58 inputs at all 16 table boundaries
and their neighbours, subnormal/normal boundaries, one and its neighbours,
the largest finite input, and three old one-ulp discrepancies. A symbolic
three-way choice keeps a real model call in the formula; the prepared IR
retains both that call and its model body at both pointer widths. Its
false counterpart has two failing choices and one passing choice.
Both positive fixtures fail with the exact baseline at both widths.
The directed-rounding fixture fails at the same check with both binaries
and stays KNOWNBUG under #920.

The corrected port's focused twelve configurations have ten passes and
two known-bug skips. The final selector own suite selects 1,974 configurations:
1,971 pass, three skip, zero fail, in 105.83 seconds. Besides the two new
directed-rounding skips, `path_facts_late_branch` is the existing skip.
The imported sample includes every seventh imported configuration plus
float, logf, log1p, rounding and fenv names: 1,157 selected, 613 pass,
544 expected skips, zero fail, in 38.70 seconds. Rust configurations run
with the selected compiler outside the snap confinement restriction.
Correctness-run elapsed times are not performance comparisons.
After timing, the fenv-only fixture drops a redundant old-accuracy input
already covered by the CORE tests. The focused twelve configurations are
rerun: ten pass and two skip. Direct baseline/candidate probes at both
widths then confirm the same downward-rounding counterexample described
below. This tightens the test without changing the measured model/binary
hashes or borrowing results from an earlier model representation.
Both executables themselves are byte-identical; only model libraries
change. The final candidate's prepared guardrail IR is byte-identical in
17 of 18 pairs after removing only temporary ModuleID lines; task 12 uses
the changed logf body. The eighteenth is audited with its actual default
64-bit target and `--unlimited-k-steps`, matching the historical harness.

## Reproducing the native check

Extract the candidate, compile it with the native oracle, then cover
`[0, 4294967296)` with disjoint subranges. The checker takes start,
exclusive end, stride and rounding mode (0 nearest, 1 downward, 2 upward,
3 toward zero). For example, one whole-range LP64 run is:

```sh
python3 - <<'PYCODE'
from pathlib import Path
s = Path('models/math.c').read_text()
s = s[s.index('// Adapted from Arm'):s.index('\nfloat log1pf(')]
s = s.replace('float logf(float x)', 'float model_logf(float x)')
Path('build/logf-native-model.c').write_text(
    'union fbits { float f; unsigned i; };\n' + s)
PYCODE
clang -O2 -frounding-math -ffp-contract=off -fno-builtin \
  tests/logf_native.c build/logf-native-model.c -lm -o build/logf-native
build/logf-native 0 4294967296 1 0
```

For ILP32 add `-m32 -msse2 -mfpmath=sse`. For the directed-rounding sample,
use start 0, end 4291821568, stride 4093 and modes 0 through 3. The checker
adds the 13 special/end-point inputs when its stride exceeds one.

## Rejecting byte-array lookup

The first integer-ix candidate stored the interval data in a
`double[16][2]`. It matched glibc natively and passed the verifier suites,
but regressed the affected solver queries. The completed screen and its
reverse-order repeat give CPU seconds as base / array candidate:

| Task | Screen | Reverse order |
| --- | ---: | ---: |
| log_5_unsafe, historical cap | 13.44 / 21.76 | 12.91 / 21.07 |
| log_1_safe | 16.08 / 35.85 | 15.74 / 36.07 |
| log_3_unsafe | 15.42 / 39.61 | 15.38 / 39.75 |
| log_5_unsafe, 60-second cap | 13.55 / 21.77 | 13.37 / 20.92 |

All verdicts match. There are no new solved log tasks, and the other three
log tasks time out on both builds. The array representation is rejected.
Its neutral results on other guards are not reused for the final candidate.

A bounded solver-free SMT dump of `log_1_safe` (30 seconds, 16 MiB output
limit) exposes the table representation. Sizes below count only the SMT
script, removing frontend/progress text:

| Representation | SMT bytes | Byte stores | Byte selects | FP mul/div |
| --- | ---: | ---: | ---: | ---: |
| fdlibm baseline | 4,454 | 0 | 0 | 14 / 1 |
| Array candidate | 18,817 | 232 | 16 | 7 / 0 |
| Balanced selectors | 8,035 | 0 | 0 | 7 / 0 |

The byte loads concatenate eight selected bytes per double. The final
representation uses two balanced integer-index choice helpers returning
the same finite double constants. Their 30 constant choices plus four
other conditionals produce 34 SMT `ite`s. Prepared IR retains those
helpers without recreating a table/global GEP. Arithmetic, coefficients,
range reduction and special cases are unchanged. This is a representation
change, with no task-dependent thresholds or numerical approximation.

After the selector's native sweep and focused tests, an isolated bounded
paired preflight gives CPU base / selector: log_5 at the historical cap
13.56 / 8.45, log_3 16.14 / 10.83, and log_5 at 60 seconds 13.29 / 8.33.
log_1_safe is 16.24 / 16.83 (+3.6%), while peak RSS is
196,828 / 103,540 KiB (-47.4%). These are diagnostic single-pair numbers;
they do not establish that every task is faster. Full suites then pass,
followed by the fresh full paired screen below.

## Verifier rounding limitation

Native directed-rounding agreement does not establish the verifier's
current behavior under `fesetround`. `roundInCurrentMode` in the loader
runs before the library models are linked and explicitly leaves their
operations rounding to nearest. Both the exact baseline and candidate
therefore fail the new directed-rounding fixture at the same check:
under downward rounding, `logf(0x1.fffffep-1f)` should have bits
`0xb3800001`, but gives nearest `0xb3800000`. The fixture is KNOWNBUG at
both pointer widths. Issue #920 tracks making applicable library models
honor the caller's mode; this change leaves that loader policy intact.

## Fixture audit and measurement setup

The exact baseline is main `25febe36d7aedef77d4ed599212eefa073e4e3b8`.
Source changes affect only the math model. Baseline and candidate use the
same Release executable and unchanged model objects; baseline math is
compiled from that revision with the same clang 23.1.6 and model flags,
then linked in its own library directory. The executable bytes are
identical. Full paired screens follow completed model builds and full
suites, with no overlapping work from this task.
Runs are local on this shared host, pinned to CPUs 0-9, with at most ten
correctness/build workers and three timing workers. Paired base/head
executions alternate order and use the same CPU for each pair. Results
from this host are screening measurements, with possible host/load noise.

Issue #591's previous expf survey used SV-Benchmarks
`55691fcec091b80732d047a59aca1a37ac2453c8`. All seven `log_*` preprocessed
inputs and YAML definitions are byte-identical to current GitLab main
`033f2a20c9384f79225e98d060a7b3719d5a66e7`, all ILP32. Thus the same seven
inputs measure both that survey and current tasks; no duplicate timing
is needed. The actual historical action, run `45926549024` at Vereda
`297595301fe085b07307cdf412f3227986a1cca8`, records SV-Benchmarks revision
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25` in its report-job log. All seven
preprocessed log inputs are also identical between that action and current
upstream. Five YAMLs are identical; the other two, `log_3_unsafe` and
`log_5_unsafe`, only gained the coverage-error-call property. Their
unreach-call expected verdicts and ILP32 data models are unchanged.
Their flags are `-m32 --incremental-bmc` and the unreach-call
property, with a 60-second wall cap and 6,000,000,000-byte address-space
limit. Historical guardrails use their established 200-second cap and
models; the eighteenth uses `--unlimited-k-steps`. Timeout runs are
censored: their wall cutoff is retained, their incomplete child CPU/RSS
accounting is excluded from quantitative comparisons.

Follow-up issues: #907, #909, #920, #617, #661. Issue #907 includes the
remaining log1pf kernel; #909 tracks cross-call mathematical facts.

## Paired measurements

The final selector screen completes all 18 historical guardrail pairs
with matching verdicts and no timeout. No pair crosses the repository's
1.5x plus 2-second wall regression criterion, or the 1.5x plus 200-MiB
RSS criterion. Task 12 is faster; the other 17 CPU ratios are between
-4.6% and +4.8%, small shared-host differences without an algorithmic
speed claim. All 50 process records are intact, with no write errors and
unchanged frozen source/model hashes.

CPU seconds and peak RSS in MiB for the final paired screen follow.
`F` is FAILED, `S` SUCCESSFUL, and `TO` is the 60-second wall cutoff.
A slash shows base / candidate. Censored CPU and RSS are omitted.

| ID | Verdicts | CPU seconds | Peak RSS MiB |
| --- | --- | ---: | ---: |
| 1 | F / F | 112.03 / 106.87 | 757.6 / 788.0 |
| 2 | F / F | 98.45 / 102.47 | 780.3 / 796.0 |
| 3 | F / F | 103.74 / 99.99 | 778.4 / 765.2 |
| 4 | F / F | 100.76 / 105.62 | 790.3 / 782.8 |
| 5 | S / S | 110.22 / 106.87 | 314.4 / 303.0 |
| 6 | S / S | 104.92 / 107.35 | 306.9 / 310.9 |
| 7 | F / F | 102.21 / 106.50 | 236.5 / 236.5 |
| 8 | F / F | 109.75 / 104.76 | 872.1 / 891.9 |
| 9 | S / S | 1.33 / 1.38 | 138.4 / 138.3 |
| 10 | S / S | 0.98 / 0.99 | 129.3 / 129.8 |
| 11 | F / F | 116.74 / 121.10 | 253.2 / 252.6 |
| 12 | F / F | 13.11 / 8.49 | 228.6 / 166.9 |
| 13 | F / F | 107.49 / 108.09 | 688.2 / 680.9 |
| 14 | F / F | 11.17 / 11.27 | 168.2 / 172.2 |
| 15 | S / S | 84.38 / 84.54 | 311.5 / 311.4 |
| 16 | S / S | 7.16 / 7.33 | 132.9 / 133.6 |
| 17 | S / S | 81.15 / 84.04 | 747.3 / 725.4 |
| 18 | S / S | 102.38 / 101.33 | 518.4 / 502.8 |
| 19 | S / S | 0.14 / 0.13 | 47.2 / 47.1 |
| 20 | S / S | 15.56 / 16.13 | 192.1 / 101.2 |
| 21 | TO / TO | -- | -- |
| 22 | F / F | 15.14 / 10.28 | 221.5 / 152.1 |
| 23 | TO / TO | -- | -- |
| 24 | F / F | 12.72 / 8.00 | 222.7 / 164.9 |
| 25 | TO / TO | -- | -- |

Historical IDs are:

1. `combinations/`
    `Problem05_label40+token_ring.02.cil-1`
2. `combinations/`
    `Problem05_label41+token_ring.01.cil-1`
3. `combinations/`
    `Problem05_label44+token_ring.02.cil-1`
4. `combinations/`
    `Problem05_label47+token_ring.01.cil-1`
5. `combinations/`
    `gcd_1+newton_2_5`
6. `combinations/`
    `gcd_1+newton_3_5`
7. `combinations/`
    `gcd_2+newton_3_7`
8. `floats-nonlinear/`
    `coral-benchmark20`
9. `hardness/`
    `hardness_kloop_100_1loop_file-46`
10. `hardness/`
    `hardness_kloop_50_1loop_file-76`
11. `hardware-verification-bv/`
    `btor2c-lazyMod.brp2.4.prop1-func-interl`
12. `neural-networks/`
    `log_5_unsafe.c-amalgamation`
13. `neural-networks/`
    `poly_8_8_8_thresh_3_unsafe.c-amalgamation`
14. `neural-networks/`
    `softmax_7_unsafe.c-amalgamation`
15. `seq-pthread/`
    `cs_fib_longer-1`
16. `hardness/`
    `hardness_kloop_100_1loop_file-172`
17. `nla-digbench-scaling/`
    `fermat1-ll_valuebound20`
18. `uthash-2.0.2/`
    `uthash_SFH_test9-2`

IDs 19-25 are neural-network `log_0_safe`, `log_1_safe`, `log_2_safe`,
`log_3_unsafe`, `log_4_safe`, `log_5_unsafe` and `log_6_safe`, each with the
`.c-amalgamation.i` suffix. Historical task 12 is also `log_5_unsafe`, kept
at its original 200-second guardrail cap as well as the issue's 60-second
cap in task 24.

The seven log tasks retain the same outcome set: four completed and three
60-second cutoffs on both binaries. No additional task is solved. The
historical log_5 pair uses 35.2% less CPU (13.11 to 8.49 seconds), log_3
uses 32.1% less (15.14 to 10.28), and log_5 at 60 seconds uses 37.1% less
(12.72 to 8.00). log_1_safe uses 3.7% more CPU (15.56 to 16.13, 0.57
seconds) and 47.3% less peak RSS (196,684 to 103,672 KiB). These results
support the selector representation on these queries, not a claim that
every task is faster.

Reverse-order repeats confirm the affected comparisons, with all verdicts
matching and no cutoff: historical log_5 CPU 11.77 / 7.43, log_3
14.04 / 9.39, log_5 at 60 seconds 11.16 / 6.83, and log_1_safe
14.50 / 15.23. The three unsafe-query reductions are 36.9%, 33.1% and
38.8%; log_1_safe takes 5.0% more CPU (0.73 seconds) with 45.3% less peak
RSS, 196,156 / 107,208 KiB. These reverse pairs remove an order ambiguity:
all four affected task IDs are even, so their full-screen candidate ran
first. The baseline and candidate share a CPU within each pair.
