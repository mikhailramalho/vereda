# Preserve exact strtod results with smaller balanced tables (#1527)

The constant-scale variant was rejected for a wrong FAILED. With a symbolic
ASCII digit D in '0'..'3', `strtod("1eD", 0)` must equal the corresponding
1, 10, 100 or 1000. Routing a symbolic exponent to the bounded fallback admits
other results. This program is SUCCESSFUL on main but FAILED
on the rejected variant at both widths. Concrete comparisons and the original
regression set missed this loss of precision. The constant gate and the change
to `llvm.is.constant` have both been reverted; program intrinsic semantics are
unchanged.

The retained change replaces the decimal switch with balanced conditional
tables containing powers 0..10 for float, 0..22 for double and 0..27 for long
double. The existing exact-path guards are unchanged, so every accepted index
is in the selected table. For each such index the selected TYPE value is the
same cast of the same long-double literal as before. The integer conversion
and single rounded division or multiplication are unchanged. This establishes
bit-identical results throughout the previous exact path, including symbolic
scales. Hexadecimal conversion, fallback conditions, parsing, memory checks,
rounding mode checks, signs, end pointers and errno handling are unchanged.

The new symbolic-exponent regression contains that program, with an
unreach-call property and RUN lines for both widths. The earlier symbolic-digit,
fixed-fraction test remains useful coverage for exact significands and division;
its comment no longer refers to the rejected walk-time constant mechanism.

The comparison is against the original worktree before either variant, not the
older head measured by the December 11 audit. Timings are single observations, guides only.

The original exploration measured three rounds of the nonstring tests. The
following wall / solve / SMT numbers are medians, in seconds / seconds / bytes.
The constant-scale variant is disqualified despite its faster times.

| Exploratory variant | -m32 | -m64 | Decision |
| --- | ---: | ---: | --- |
| Original model | 0.551 / 0.354 / 55,062 | 0.457 / 0.260 / 58,170 | Baseline |
| Smaller balanced table | 0.475 / 0.281 / 52,736 | 0.359 / 0.156 / 55,844 | Retained |
| Select fixed-scale operation results | 0.530 / 0.325 / 59,627 | 0.461 / 0.258 / 62,735 | Slower |
| Constant-scale gate | 0.360 / 0.175 / 43,827 | 0.297 / 0.110 / 46,935 | Rejected: wrong FAILED |

Fresh measurements of the final code use three before/after rounds without
ctest running. Wall includes the front end; solve sums the solver timers.
SMT bytes come from a separate `--dump-smt-too` run. Both versions return the
expected FAILED for the nonstring memory error in every run and dump.

| Nonstring test | Original wall s / solve s / SMT bytes | Retained wall s / solve s / SMT bytes |
| --- | ---: | ---: |
| -m32 | 0.571 / 0.369 / 55,062 | 0.502 / 0.301 / 52,736 |
| -m64 | 0.472 / 0.272 / 58,170 | 0.360 / 0.161 / 55,844 |

The retained table reduces fresh median wall time about 12% at -m32 and 24% at
-m64, and solve time about 18% / 41%. SMT shrinks about 4% in each width. These
formulas still contain all four FP divisions (no FP multiplications for this
fixture); bitvector multiplications remain 18 and ites fall from 201 to 197.
The smaller lookup improves selection without removing exact operations.
Main has the same original nonstring SMT sizes.

All 115 RUN configurations across 32 conversion-related fixtures (the 114
strtofp configurations plus the external-errno test) retain their expected
verdicts. The symbolic-exponent regression is SUCCESSFUL before and after at
both widths; the rejected gate is FAILED at both widths. The totals below ran
alongside ctest and describe coverage, not isolated performance.

| Width | RUN configurations | Original wall s / solve s / SMT bytes (sum) | Retained wall s / solve s / SMT bytes (sum) |
| --- | ---: | ---: | ---: |
| -m32 | 57 | 16.273 / 1.723 / 723,521 | 16.207 / 1.650 / 720,741 |
| -m64 | 58 | 16.463 / 2.071 / 755,744 | 17.186 / 1.634 / 752,964 |

The real tasks use their LP64 model and YAML properties:
valid-memsafety for seq-1, no-overflow for sleep-2 and sleep-4. These are single
before/after samples without ctest running. Original samples are reused from
the unchanged baseline measured earlier; the retained variant is rerun with the
same commands and properties. Wall and solve exclude dump overhead;
SMT bytes sum the formulas across all visited incremental bounds, including the
failing bound. All ordinary runs and dumps keep the expected FALSE_DEREF or
FALSE_OVERFLOW result.

| Task | Original wall s / solve s / SMT bytes | Retained wall s / solve s / SMT bytes |
| --- | ---: | ---: |
| seq-1 | 0.292 / 0.079 / 7,767 | 0.298 / 0.081 / 7,767 |
| sleep-2 | 19.481 / 17.648 / 2,374,318 | 17.955 / 16.128 / 2,349,330 |
| sleep-4 | 22.072 / 20.171 / 2,361,237 | 22.580 / 20.730 / 2,336,249 |

In these single local samples, sleep-2 is about 8% faster; seq-1 and sleep-4
remain close to baseline (sleep-4 is about 2% slower). Both sleep formulas
shrink about 1%. The pull request's bench job times the suite.

The suite passes, and so do the 114 strtofp test runs.

The native harness extracts the actual candidate parser and conversion code,
without substituting any query or conversion logic. All 1,452 signed decimal
comparisons with glibc pass: 252 float, 540 double and 660 long double inputs,
covering every admitted decimal scale. It compares result bits (ten value bytes
for x87 extended) and end pointers; fallback stubs abort if unexpectedly called.
The run uses Clang 23 AddressSanitizer and UndefinedBehaviorSanitizer. Both new
regressions also pass natively with those sanitizers: all nine admitted digits
for the fixed fraction and all four admitted digits for the exponent.

Native sanitizer runs cover the 64-bit host; the verifier tests cover both
-m32 and -m64.

Follow-up issues: none.
