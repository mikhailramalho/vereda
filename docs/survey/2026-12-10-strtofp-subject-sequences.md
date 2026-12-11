# Parse floating conversion subject sequences (#1125)

`models/stdlib.c` now scans C-locale decimal and hexadecimal numbers,
optional signs and whitespace, infinity, and NaN payloads. Incomplete exponents
and payloads leave the end at the last valid prefix; failed conversions return
zero and leave the end at the original pointer. Scanning continues after the
arithmetic limits are reached, with saturating counters to avoid integer overflow.

Each destination type accumulates an integer significand and an exact scale,
then performs one multiplication or division. Decimal limits are 15 significant
digits for float/double and 19 for the x87 long double; the integer must be
exactly representable. Exact decimal powers extend through 10^10, 10^22 and
10^27 respectively. Hexadecimal powers include subnormals and are constructed
by repeated squaring. Unsupported values remain nondeterministic with the parsed
sign: an incorrectly rounded concrete answer would make the model unsound.
Locale and wide-character entry points are outside this change.

Safe/false regression pairs cover every form and rounding boundaries in both
pointer widths. Every example was checked against host libc using LLVM 23 clang
with `-fsanitize=address,undefined`. Leak detection was disabled because LSan
cannot operate under the sandbox's ptrace restrictions; ASan and UBSan remained
enabled. A fixed-seed differential host harness also checked 1,512 inputs in all
three types: all end pointers and all deterministically computed values matched
libc. Scratch harnesses are in `scratch-codex/`, outside the proposed changes.

The worktree build produced both `models-32.bc` and `models-64.bc` using the
provided LLVM 23 and dependency cache. The focused ctest run reported:

```
100% tests passed, 0 tests failed out of 38
```

This includes 36 Vereda regressions and two imported tests. The imported
`esbmc/github_8702_strtod` success test still skips. A direct run passes its
first `strtod("0.3")` assertion, then fails at `atof("0.7")`: `atof` has no model.
Its later assertions also bound long significands and require a particular
underflow result, beyond the requested deterministic subset. Its mode was
therefore not promoted; adding `atof` is outside this three-model change.

Full `ctest -L vereda -j5` coverage completed in two calls on CPUs 70–74.
The first reached the requested 290-second outer limit after 2,501 completed
checks with no failures. A second call selected the 1,386 remaining checks:

```
100% tests passed, 0 tests failed out of 1386
```

Together the logs cover all 3,887 labeled checks, with zero failures and five
existing skips. The logs are `build-codex/ctest-vereda-{1,2}.log`; the focused
run is `build-codex/ctest-strtofp.log`.

No speed claim is made. The remaining nondeterministic arithmetic is the
intentional scope of #1125; no additional follow-up work is proposed here.

A hexadecimal input whose digits and scale are exact can still pass the largest finite value; the product is then infinity, as glibc returns, and the model sets errno to ERANGE there (C17 7.22.1.3p10).
