# What the strtod model costs (#1360)

The bench check missed a slowdown in #1360: `lib_strtofp_32_nonstring_false`
went from 0.12 s / 51 MB to 1.83 s / 152 MB in CI, under both of its
thresholds (#1521 adds one for short tests). This entry measures where the
model's cost lies, on the PR head before the directed-rounding change, which
only routes non-nearest modes to the fallback.

**Regression tests.** The 41 tests that call strtod, strtof, strtold or atof
(60 RUN lines) ran three times with main and with the PR. All 53 CORE lines
meet their headers on the PR, and 19 lines that main got wrong now give their
expected SUCCESSFUL. Only the two nonstring tests are much slower: median
0.19 → 4.2 s and 43 → 146 MB at -m32, 0.20 → 2.0 s and 43 → 117 MB at -m64.
Conversions of concrete strings fold cheaply; the cost is not per call.

**Real tasks.** Twenty sv-benchmarks tasks with a strtod-family call
(coreutils, Busybox, argv-c) ran with their own property for 60 s. Three
finish on both builds: seq-1 is unchanged (0.35 → 0.34 s), sleep-4 is 8%
slower (29.4 → 31.7 s) and sleep-2 31% slower (26.6 → 34.8 s); all three are
FALSE as expected. The other seventeen time out on both. In sleep-2 most of
the extra cost is in parsing and the path conditions it adds, not in the
arithmetic.

**Where the nonstring cost lies.** The test reads three bytes with no
terminator, so after the invalid read the walk explores symbolic bytes and the
model's arithmetic. The PR's SMT is 205 KB against main's 7 KB, with 4 FP
divisions, 4 FP multiplications, 58 bitvector multiplications and 647 ites.
Scratch variants of the model, each a deliberate change and not a patch:

| Variant (solve s, -m32 / -m64) | |
| --- | --- |
| PR model | 3.09 / 2.12 |
| fallback for every finite number | 0.72 / 0.28 |
| decimal scale fixed at 1 | 0.98 / 0.35 |
| no division | 1.35 / 1.92 |
| no multiplication | 2.12 / 1.16 |

The exact path with a symbolic power of ten dominates; neither operation alone
explains it. The parser stays substantial: the fallback-only formula is still
about 150 KB, and the walk takes about 0.2 s against 0.003 s for the old
model. Replacing the parser hides the memory error, so it is not an option.

**Incremental solving** cuts the nonstring solve time by about 42% but makes
sleep-2 about 60% slower, so it is no general fix.

The model is right where main was wrong, and its cost shows on real tasks
only in sleep-2, so #1360 lands with it.

Follow-up issues: #1527.
