# Fortified copy models and internal string aliases

Issue #821 identified fortified libc calls left bodyless when LLVM cannot
prove that the supplied object size covers the write. The unknown-call
fallback lost the copied bytes and the terminating bounds check. Add
models for `__memset_chk`, `__memcpy_chk`, `__memmove_chk`,
`__mempcpy_chk`, and `__strcpy_chk` that check the supplied size and then
use the existing primitive models. `__chk_fail` calls `abort`, preserving
the existing termination and property semantics.

The byte-copy checks reject `len > destlen`; equality is valid. The string
check rejects `strlen(src) >= destlen`, accounting for the terminating
byte without adding one to a potentially maximal length. `mempcpy` returns
the pointer just after the copied bytes. Overlapping moves use `memmove`.

`__strdup` delegates to `strdup`. `__strtoul_internal` delegates to
`strtoul`: glibc uses its fourth argument to enable locale digit grouping,
but the supported C locale has no grouping or thousands separator. Tests
exercise both argument values and stop at the comma in `1,234`.

References: [glibc integer conversion][strtol] and
[the C locale's grouping fields][locale].

[strtol]: https://codebrowser.dev/glibc/glibc/stdlib/strtol_l.c.html
[locale]: https://sourceware.org/glibc/manual/2.24/pdf/libc.pdf#page=199

## Validation

Baseline: `ebbd4b6d8b3e4810b6505d7bc31b623e31ceacd4`.
Candidate source: `422c17053a1e3ddc666016421cd07f4fa59fad7a`.
Build: RelWithDebInfo, LLVM 23.1.6, camada 0.27, mimalloc 3.7.0.
All builds and runs used the same host; build and regression workers were
restricted to CPUs 30--34 and 70--74, with at most ten workers.

Eight regression tests were written before the models. Seven fail on the
baseline; the deliberately false assertion already fails there. All eight
pass with the models, including the string bound equal to its length.
After strengthening the valid strcpy call to overwrite different bytes,
the focused eight-test run also passed (1.10 seconds wall time).
Final review added ILP32 configurations for all eight cases; the sixteen
configurations pass on both pointer widths.
Native glibc checks agree on the successful results and on SIGABRT for all
five insufficient bounds. Prepared IR retains all five fortified call
names and both internal aliases, and links their model definitions.

Before the final strengthening of strcpy's data checks, the complete
Vereda suite selected 1,524 tests: no failures, one existing skip,
135.42 seconds wall time. The imported every-seventh sample selected
934 tests: no failures, 490 skips, 43.07 seconds wall time. The sample
completed within its 300-second overall cap.

## Guardrails

The guardrail set uses seventeen archived SV-Benchmarks tasks from
`f3feef51`, each with its YAML data model and unreach-call property, plus
`uthash_SFH_test9-2.i` at the requested default width with
`--unlimited-k-steps`. Runs use incremental BMC, a 200-second wall limit,
and a 6 GB address-space limit. Each pair runs sequentially on one
physical core among CPUs 30--34, alternating which build runs first.

All eighteen verdicts agree. Initial total CPU time was 1,687.12 seconds
for the baseline and 1,691.68 seconds for the candidate (+0.27%). Peak RSS
was 910,264 versus 913,680 KiB. Individual initial RSS changes ranged from
-5.3% to +4.3%. CPU times below include compilation; RSS is peak process
memory. The table records the initial sweep.

| Task | Base CPU s | Head CPU s | Time | RSS |
| --- | ---: | ---: | ---: | ---: |
| label40/token_ring.02 | 114.88 | 114.6 | -0.2% | +4.3% |
| label41/token_ring.01 | 106.4 | 104.81 | -1.5% | -1.3% |
| label44/token_ring.02 | 106.48 | 107.67 | +1.1% | +0.8% |
| label47/token_ring.01 | 117.98 | 119.42 | +1.2% | +1.0% |
| gcd_1+newton_2_5 | 121.73 | 122.99 | +1.0% | -5.3% |
| gcd_1+newton_3_5 | 115.31 | 116.08 | +0.7% | +2.5% |
| gcd_2+newton_3_7 | 116.2 | 113.57 | -2.3% | +0.1% |
| coral-benchmark20 | 111.93 | 116.48 | +4.1% | +0.4% |
| hardness100/46 | 1.55 | 1.55 | +0.0% | -0.4% |
| hardness50/76 | 1.13 | 1.11 | -1.8% | -1.1% |
| lazyMod.brp2.4 | 132.89 | 122.82 | -7.6% | +2.5% |
| log_5_unsafe | 114.89 | 125.93 | +9.6% | -3.7% |
| poly_8_8_8 | 111.75 | 110.49 | -1.1% | -0.9% |
| softmax_7 | 110.83 | 110.51 | -0.3% | -0.2% |
| cs_fib_longer-1 | 85.55 | 86.27 | +0.8% | +1.1% |
| hardness100/172 | 8.23 | 7.61 | -7.5% | -1.5% |
| fermat1/valuebound20 | 143.12 | 141.16 | -1.4% | +1.4% |
| uthash_SFH_test9-2 | 66.27 | 68.61 | +3.5% | -2.3% |

The three CPU differences above 5% were repeated with reversed build
order on CPUs 30--32:

| Task | Repeat base CPU s | Repeat head CPU s | Time | RSS |
| --- | ---: | ---: | ---: | ---: |
| lazyMod.brp2.4 | 108.39 | 117.90 | +8.8% | -4.9% |
| log_5_unsafe | 110.16 | 100.28 | -9.0% | +6.0% |
| hardness100/172 | 8.21 | 8.28 | +0.9% | +6.6% |

Both large timing differences reversed sign, and their observed ranges
overlap. The smaller hardness difference disappeared. These differences
remain unresolved timing noise; no stable time regression appeared. All repeated
verdicts agree. The first-sweep aggregate summarizes these guardrails.

## Review: actual destination bounds

The deliberately false assertion is an existing-behavior guard, not a
baseline-failing demonstration. Ten new configurations cover all five
fortified copy models at ILP32 and LP64. Each supplies a bound larger than
the actual two-byte destination, with nondeterministic length/bound inputs
that retain the fortified calls through LLVM. The wrapper accepts its
supplied bound, and the ordinary copy reports the actual object overflow.
All ten are incorrectly SUCCESSFUL on main and FAILED with the PR, with
an explicit bounds diagnostic required by the test. This distinguishes
actual memory-access checks from aborting at an insufficient supplied bound.

The strengthened fortify_copies_false.c now runs in multi-property mode.
It requires the copied-byte and untouched-suffix assertion to PASS before
the deliberate false assertion FAILS. An overall FAILED verdict alone no
longer passes this test: the bodyless main fallback can produce that verdict
without proving what the model wrote. Both ILP32 and LP64 configurations
pass with the PR models and fail the successful-property expectation on
main at fa9364a5.

## Existing printf checked variants

This PR does not add printf-family models. models/printf.c already delegates
__sprintf_chk, __snprintf_chk and __asprintf_chk, and their va_list forms,
to the corresponding unfortified writing models. Those wrappers currently
ignore flag and the advertised destination size: ordinary memory checks
validate the actual object, but do not implement glibc's independent slen
abort rule or all flag-dependent format restrictions.

The stream-output __printf_chk, __fprintf_chk, __vprintf_chk and
__vfprintf_chk forms have no dedicated model here. They retain the existing
opaque-call behavior; memory-writing checked wrappers must not be mistaken
for complete coverage of fortified output. #858 tracks the remaining
fortified string/output coverage and checked-output semantics.

Follow-up issues: #858 (remaining fortified string and output functions).
