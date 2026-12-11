# Interval candidate encoding and ECA step cost (#1417)

The starting revision is 4efb5fc4 on fix/1417-interval-step-cost. This
investigation leaves the cell widening thresholds introduced by #1384 intact.
All commands and their children use CPUs 20–39. There is no network access.

## Query comparison

An experimental binary with `Program::cell()` returning an empty threshold
list reproduces the earlier, function-local widening. It is only a measurement
control, not a proposed change. The old and current candidate logs are:

| Task | Candidate | Function thresholds | Cell thresholds |
|---|---|---|---|
| Problem12_label53 | a24 | [7,16) | [13,16) |
| Problem12_label53 | a7 | [7,2147483648) | [12,15) |
| Problem18_label40 | a18 | [7,2147483648) | [8,13) |
| Problem10_label48 | a19 | [6,2147483648) | [6,11) |

Here 2147483648 denotes the exclusive endpoint after INT_MAX, not a signed
value admitted by the range. Other candidates do not change.

With `--dump-smt-only --max-k-step 1`, the old and current step dumps have
identical structure when bitvector constants are masked. Only three lines
change for Problem12, and two each for Problem18 and Problem10. In particular:

| Task | Candidates, old/current | Step checks, old/current | Step bytes, old/current | bvsub terms, old/current |
|---|---|---|---|---|
| Problem12_label53 | 4 / 4 | 5 / 5 | 1541660 / 1541660 | 69 / 69 |
| Problem18_label40 | 4 / 4 | 5 / 5 | 1005243 / 1005243 | 24 / 24 |
| Problem10_label48 | 5 / 5 | 6 / 6 | 122646 / 122646 | 6 / 6 |

This directly tests the three proposed explanations. There are no additional
candidates or preservation checks in these queries. The hypothesis has the same
number and shape of conjuncts. It becomes stronger, not larger. Both the broad
and tight ranges use `bvult(bvsub(x, lower), upper-lower)`; there is no separate
bounded-range encoding. Changes to constants in the hypothesis and preservation
checks change the solver problem without increasing the input DAG. A stronger
hypothesis does not guarantee faster SAT/UNSAT search.

An experimental diagnostic build times each `checkJoined` call in the
single-property solver. It uses the original range encoding and the current
tight candidates; the instrumentation is not part of the patch. In its clean
run, Problem18's exact `reach_error` query alone takes 76.556 s of the
90.897 s step. Its four exact candidate queries take 5.906, 1.899, 0.090
and 0.091 s. Problem10's k=3 property queries take 13.800 s (division
abstraction) and 13.099 s (exact); all candidate queries together take about
3.06 s of the 29.988 s step. This contradicts attributing all the extra
time to discharging newly tight candidate conclusions. The hypotheses and
the solver state learned from preceding obligations affect the property
queries too.

Problem12 is more revealing: its exact candidate queries take 26.581 s for
the unchanged `a5 in [3,8)` candidate, 0.168 s for tightened `a24`,
0.177 s for tightened `a7`, and 0.173 s for the return-value candidate.
The exact property query takes 49.531 s. Its abstract property query takes
10.882 s; the total step is 93.612 s. Thus even an oracle that skipped
proving the two tightened conclusions would save little here. Removing those
conclusions while continuing to assume their tight ranges would not be a
valid proof. Choosing a weaker sufficient invariant set would require a
separate candidate-strength or proof-dependency refinement mechanism; neither
of the exact encoding experiments supplies that mechanism.

## Equivalent encoding experiment

The first experiment replaces modular subtraction with endpoint comparisons. For distinct unsigned
endpoints L and U, membership is `x >= L && x < U` when L < U, and
`x >= L || x < U` when L > U. Full and empty sets are explicit; singletons
use equality. In the second case U = 0 is valid and gives `x >= L`.
LLVM's `isUpperWrapped()` includes that case whereas `isWrappedSet()` does
not. No candidates, assumptions, checks, or proof requirements are removed.
Union ranges and conditional candidates retain their existing composition.

The endpoint step dumps contain 61, 18 and 2 `bvsub` terms instead of 69,
24 and 6 respectively; `bvult` occurrences increase from 8/8/6 to 16/14/10.
Their sizes increase slightly to 1542016, 1005512 and 122822 bytes. This is
an arithmetic-encoding experiment, not an input-size reduction.

A second exact experiment factors a non-wrapped range into equality of the
longest common high-bit prefix and endpoint comparisons on the varying suffix.
For example, [12,15) becomes `x[31:2] == 3 && x[1:0] <= 2`. The exhaustive
membership test passes. In a clean three-task run its step times were 89.659,
68.580 and 0.770+10.063 seconds for Problem12, Problem18 and Problem10.
Plain endpoints gave 80.518, 69.546 and 0.675+11.515 seconds. Factoring does
not recover the old cost of either true task and adds more code, so it is
not adopted.

An experimental addition to `kinduction_incremental.cpp` walks all 242 valid
four-bit interval representations at all 16 values, comparing the actual base
candidate violation with LLVM ConstantRange membership. This includes empty,
full, singleton, wrapped and zero-ending ranges. It passes with the endpoint
encoding and the prefix encoding. Since neither encoding is adopted, this
test is not added to
the regression suite. No C regression test is added.

## Completed measurements

Step solving times in seconds, with multiple bounds joined by `+`:

| Task | Old ranges | Current production | Plain endpoints | Prefix factoring |
|---|---:|---:|---:|---:|
| Problem12_label53 | 46.059 | 77.594 | 80.518 | 89.659 |
| Problem18_label40 | 45.467 | 71.514 | 69.546 | 68.580 |
| Problem10_label48 | 0.770+17.324 | 1.331+42.190 | 0.675+11.515 | 0.770+10.063 |

The full 42-task ECA sample (the supplied 40 plus the two additional named
tasks) uses the production encoding before and the rejected plain endpoint
encoding after. Wall time includes clang; step time lists completed solver
calls only. A timeout may therefore have substantial unreported solve time.

Baseline: 15 successful, 4 failed, 23 timeouts. Endpoint experiment: 14 successful, 4 failed, 24 timeouts. Lost answers: Problem12_label56. Capped summed wall time: 3469.327 → 3553.527 s. No new answer and no wrong answer in either run.

| Task | Before wall / step s | After wall / step s | Before → after |
|---|---:|---:|---|
| Problem10_label00 | 1.621 / 1.078 | 1.221 / 0.809 | SUCCESSFUL → SUCCESSFUL |
| Problem10_label08 | 0.751 / 0.255 | 0.754 / 0.312 | SUCCESSFUL → SUCCESSFUL |
| Problem10_label16 | 1.557 / 1.078 | 1.315 / 0.842 | SUCCESSFUL → SUCCESSFUL |
| Problem10_label24 | 18.466 / 2.902+13.798 | 24.071 / 0.781+21.658 | FAILED → FAILED |
| Problem10_label32 | 0.805 / 0.248 | 0.766 / 0.308 | SUCCESSFUL → SUCCESSFUL |
| Problem10_label40 | 8.354 / 7.716 | 9.943 / 9.493 | SUCCESSFUL → SUCCESSFUL |
| Problem10_label48 | 45.223 / 1.331+42.190 | 18.085 / 0.816+15.257 | FAILED → FAILED |
| Problem10_label56 | 120.033 / 1.015+16.064+54.660 | 120.041 / 3.285+13.979+51.063 | timeout → timeout |
| Problem11_label04 | 55.429 / 54.477 | 37.892 / 37.218 | SUCCESSFUL → SUCCESSFUL |
| Problem11_label12 | 82.469 / 40.102+40.505 | 74.593 / 19.073+54.050 | SUCCESSFUL → SUCCESSFUL |
| Problem11_label20 | 73.816 / 14.889+49.056 | 117.767 / 14.795+89.305 | FAILED → FAILED |
| Problem11_label28 | 120.029 / 14.514+100.973 | 120.035 / 22.489 | timeout → timeout |
| Problem11_label36 | 21.248 / 20.380 | 16.639 / 15.796 | FAILED → FAILED |
| Problem11_label44 | 33.978 / 33.425 | 60.183 / 59.638 | SUCCESSFUL → SUCCESSFUL |
| Problem11_label52 | 120.031 / 4.773 | 120.029 / 19.336 | timeout → timeout |
| Problem12_label00 | 120.061 / 97.407 | 120.047 / 45.944 | timeout → timeout |
| Problem12_label08 | 120.074 / 35.814 | 120.058 / 45.118 | timeout → timeout |
| Problem12_label16 | 92.441 / 89.106 | 109.296 / 106.007 | SUCCESSFUL → SUCCESSFUL |
| Problem12_label24 | 120.094 / — | 120.060 / — | timeout → timeout |
| Problem12_label32 | 120.053 / — | 120.056 / — | timeout → timeout |
| Problem12_label40 | 120.048 / — | 120.076 / 105.446 | timeout → timeout |
| Problem12_label48 | 120.060 / 42.657 | 120.112 / 91.305 | timeout → timeout |
| Problem12_label56 | 107.992 / 104.360 | 120.055 / — | SUCCESSFUL → timeout |
| Problem13_label04 | 120.071 / — | 120.077 / — | timeout → timeout |
| Problem13_label12 | 120.066 / — | 120.066 / — | timeout → timeout |
| Problem13_label20 | 120.080 / 102.178 | 120.069 / — | timeout → timeout |
| Problem13_label28 | 120.089 / — | 120.072 / 101.314 | timeout → timeout |
| Problem13_label36 | 120.081 / 96.114 | 120.081 / 109.729 | timeout → timeout |
| Problem13_label44 | 120.082 / 83.971 | 120.080 / — | timeout → timeout |
| Problem13_label52 | 120.086 / 90.016 | 120.077 / 107.551 | timeout → timeout |
| Problem14_label00 | 1.435 / 0.971 | 1.613 / 1.163 | SUCCESSFUL → SUCCESSFUL |
| Problem14_label08 | 120.039 / 6.191+12.016+40.197+41.734 | 120.038 / 6.709+14.148+36.126+51.742 | timeout → timeout |
| Problem14_label16 | 0.860 / 0.407 | 0.895 / 0.442 | SUCCESSFUL → SUCCESSFUL |
| Problem14_label24 | 7.045 / 6.594 | 7.793 / 7.343 | SUCCESSFUL → SUCCESSFUL |
| Problem14_label32 | 120.038 / 7.818+14.628+47.063 | 120.026 / 1.336+17.888+41.795 | timeout → timeout |
| Problem14_label40 | 120.033 / 1.018+11.433+25.418+74.426 | 120.031 / 1.017+12.803+30.567+43.613 | timeout → timeout |
| Problem14_label48 | 120.035 / 1.086+16.777+33.304+56.175 | 120.036 / 1.425+12.926+34.486+46.477 | timeout → timeout |
| Problem14_label56 | 120.033 / 2.324+16.108+47.717 | 120.037 / 1.044+22.887+25.745 | timeout → timeout |
| Problem15_label04 | 120.047 / — | 120.043 / — | timeout → timeout |
| Problem15_label12 | 120.053 / — | 120.043 / — | timeout → timeout |
| Problem12_label53 | 80.938 / 77.594 | 105.133 / 101.725 | SUCCESSFUL → SUCCESSFUL |
| Problem18_label40 | 73.583 / 71.514 | 84.223 / 82.029 | SUCCESSFUL → SUCCESSFUL |

All 130 minepump_spec3 and minepump_spec5 tasks retain their answers in the
endpoint experiment: 81 successful and 49 failed before and after, with no
wrong answer. This covers the 32 proofs required by the issue. The final
production source is unchanged and therefore retains the original proof
obligations and encoding.

## Final checks

build: exit 0, wall 50.254 s.

ctest-odd: exit 0, wall 71.101 s.

```text
100% tests passed, 0 tests failed out of 2081
Total Test time (real) =  71.06 sec
```

ctest-even: exit 0, wall 99.627 s.

```text
100% tests passed, 0 tests failed out of 2080
Total Test time (real) =  99.59 sec
```


Five existing test invocations were marked skipped: both runs of
`interval_calls_contexts_safe`, both runs of
`termination_pointer_phi_list_safe`, and `path_facts_late_branch`.
Those skipped cases remain unverified; the other 4,156 invocations passed.

The experimental exhaustive range test passed for both endpoint and prefix
encodings (the complete kinduction_incremental unit test took 0.13 s in
each run). It checks 3,872 range/value combinations as well as the existing
conditional and union-range cases in that unit. No new C test was added.

No verifier optimization is retained. The measurements identify changed
constants and solver search under stronger hypotheses as the cost, rather
than larger formulas or more surviving candidates. The experiments do not
provide a general cheaper encoding that preserves all observed answers.
Selecting only sufficient candidate strengths needs a new proof refinement
mechanism and is left outside this change, as requested for new mechanisms.
The full 1,140-task ECA directory was not rebenchmarked; the requested sample
and three issue examples were. Final timing confirmation on the benchmark
machine remains necessary; these are shared-machine guides.

The plain endpoint encoding is rejected. Problem12_label56 was successful
on the current production encoding in 107.992 s (104.360 s step solve), but
the clean endpoint run times out at 120 s without completing its first step
solve. This violates the requested preservation of ECA answers. Other
regressions include Problem11_label44 (33.425 to 59.638 s step solving) and
Problem11_label20 (14.889+49.056 to 14.795+89.305 s). The clear gain on
Problem10_label48 is insufficient to justify this trade. Both experimental
encodings and their test addition are removed from the final source tree;
the production verifier and its tests are identical to the starting revision.

Follow-up issues: #1417 stays open for choosing, per proof, a candidate no stronger than the proof needs; the ECA timings above are from the shared machine and need the benchmark machine to confirm them.
