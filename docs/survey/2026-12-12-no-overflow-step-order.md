# No-overflow induction: prioritize a finite reachable prefix (#1349)

## Current diagnosis

The starting source is main `957c9a28e`, including #1603. SV-Benchmarks is
`7512b3bc770334ca27c143bcdcc85ca3d15b79da`. The live issue could not be fetched:
this job prohibits network access and gh. The supplied task description and
the previous local issue brief provide the issue evidence.

The original first-step stall has moved. On current main,
`nla-digbench-scaling/ps3-ll_valuebound1.c` answers TRUE at base bound 3 in
0.202 seconds including compilation; its step takes 0.049 seconds. There are
14 step checks rather than the historical 15. Nonconstant products and their
overflow predicates are already uninterpreted functions in the step, with
no exact refinement. Later steps still accumulate expensive exact linear
arithmetic, overflow predicates, and congruence constraints. The reachable
base can instead fold its concrete arithmetic and finish without these
arbitrary-state queries. Other tasks stall in reachable base queries and
cannot benefit from avoiding a step.

Commit `413fc0fb3` changed two things together: aggregate step queries and
exact nonconstant products under no-overflow. The supplied benchmark-box
comparison lost 59 answers, gained 11, and increased time on tasks both
answered from 672 to 1,666 seconds. Exact multiplication makes the solver
relate arbitrary 64-bit operands, their products, and their overflow bits;
source polynomial identities also constrain these arbitrary states through
paths ending in error routines. These are large bit-vector circuits even
under ILP32, since the benchmark state often uses `long long`. Reachable
base operands frequently fold to constants instead. Joining queries does
not remove that cost and can expose more cones at once. That combined
attempt was not rerun or reapplied. This change keeps main's product
abstraction, phase ordering, and solver queries.

## Exact scheduling rules evaluated

All three candidates inspect the current base prefix, excluding internal
candidate-validation checks. A prefix is eligible only when every program
check folds to false, at least one unwinding cut remains open, and every
open cut has a known SCEV completion bound strictly beyond the current
bound. Recursion or an unknown bound prevents deferral. No satisfiability
answer is used to delete a program check.

* **Next-bound rule:** defer only if every exposed cut's certificate fits
  within the next bound selected by the existing bound-growth schedule.
  The experimental binary computes that bound from the least open cut,
  the driver's existing doubling schedule, and `k-step` alignment.
* **Finite-prefix rule:** advance the reachable base through eligible
  finite cuts, reconsidering the condition after each base bound. A newly
  exposed nonconstant program check or unbounded cut restores induction.
  Loop retirement and base validation of candidates still happen before
  the scheduling decision.
* **Settled-step finite-prefix rule:** additionally require an active loop's
  step to have returned a settled inconclusive result under its current
  candidates. Thus an untried step gets the opportunity to prove the program
  before finite-base priority applies. The existing `solvedDepth`,
  `stepSettled`, and `stepHolds` records supply this condition; candidate
  invalidation clears the depth. An inconclusive inner-loop
  overapproximation is not settled and does not trigger deferral.

At the last configured bound all rules retain the normal induction
opportunity. This matters when the finite completion bound lies beyond
`max-k-step`. The property-file frontend normally selects unlimited bounds
and a step of two; merely guarding on the default maximum would therefore
have no effect on these runs. That proposed gate was replaced by the
next-bound rule before measuring candidates.

Deferral emits no verification verdict. The base still checks its complete
reachable prefix and every newly exposed overflow. SUCCESSFUL still needs
complete base unwinding or all existing induction obligations; FAILED still
needs a reachable base counterexample. SCEV metadata chooses work order,
never discharges a cut. Certificates concern only exposed cuts, not loops
or recursive calls hidden beyond them. No time, solver budget, new depth
cap, arithmetic abstraction, or check suppression chooses the order.

The rule does not need new analysis of source assumptions. A type-derived
finite certificate can select base priority while the ordinary base solver
uses the source's tighter assumed input bound to finish much earlier.
It retains the existing incremental growth schedule instead of jumping to
the potentially large certificate. For the cubic bound-20 regression that
schedule visits 1, 3, 7, 15, and 31.

Finite bounds can be type-derived and large. This is a scheduling tradeoff,
not a general guarantee of faster execution or preservation of all timed
proofs on programs outside the measured sample. In particular, a useful
early step for a large finite loop can be postponed. The final-bound test
covers the explicit configured-limit case; the full benchmark comparison
is still needed.

## Measurement method and results

The fixed sample has 20 tasks from each of `nla-digbench-scaling`,
`nla-digbench`, and `recursified_nla-digbench`, all with ILP32 YAML metadata.
Selection uses Python random seed 1349 over sorted eligible YAML files.
Forced scaling entries are `ps3-ll_valuebound1`, `ps3-ll_valuebound20`, and
`cohendiv-ll_unwindbound1`; each other family forces its `ps2`, `ps2-ll`,
and `ps3-ll` variants. The table below specifies the complete manifest.

Each configuration uses the same frontend, LLVM 23 clang, `-m32`, the
no-overflow property file, `--incremental-bmc --k-induction`, and an external
`gnutimeout -s KILL 60`. Controllers and descendants are pinned to CPUs
60–69, with at most two verifiers at once. The sample is run separately for
main and each candidate. Logs, binaries, source snapshots, the manifest,
and JSON results are retained in the ignored scratch directory. Some
baseline measurements overlap compilation and the small focused regression
selection. These are single loaded-machine observations, not controlled
speedup estimates or the benchmark-box comparison.

| Configuration | TRUE | FALSE | UNKNOWN | TIMEOUT | Correct answers | Induction TRUE | Total wall seconds |
|---|---:|---:|---:|---:|---:|---:|---:|
| baseline | 24 | 17 | 0 | 19 | 41 | 2 | 1256.741 |
| next | 24 | 17 | 0 | 19 | 41 | 2 | 1242.822 |
| finite | 27 | 20 | 0 | 13 | 47 | 0 | 957.751 |
| settled | 27 | 19 | 0 | 14 | 46 | 2 | 925.397 |

`baseline` is current main; `next` is the next-bound candidate;
`finite` is the retained finite-prefix candidate; `settled` additionally
requires a settled inconclusive step but fails the no-loss condition.
All TRUE/FALSE answers agree
with the YAML expectations. No timeout is counted as a proof.

**next:** 0 gained answers, 0 lost answers.
Main/candidate wall time on the 41 tasks both answer is 116.666 / 102.749 seconds.
Gains: none.
Losses: none.

next, nla-digbench-scaling: 17/20 answered.
next, nla-digbench: 13/20 answered.
next, recursified_nla-digbench: 11/20 answered.

**finite:** 6 gained answers, 0 lost answers.
Main/candidate wall time on the 41 tasks both answer is 116.666 / 152.215 seconds.
Gains: `nla-digbench/ps2.c`, `nla-digbench/ps3-ll.c`, `recursified_nla-digbench/recursified_ps2.c`, `recursified_nla-digbench/recursified_ps3-ll.c`, `recursified_nla-digbench/recursified_ps4-ll.c`, `recursified_nla-digbench/recursified_sqrt1.c`.
Losses: none.

finite, nla-digbench-scaling: 17/20 answered.
finite, nla-digbench: 15/20 answered.
finite, recursified_nla-digbench: 15/20 answered.

**settled:** 6 gained answers, 1 lost answer.
Main/candidate wall time on the 40 tasks both answer is 58.928 / 55.023 seconds.
Gains: `nla-digbench/ps2.c`, `nla-digbench/ps3-ll.c`, `recursified_nla-digbench/recursified_ps2.c`, `recursified_nla-digbench/recursified_ps3-ll.c`, `recursified_nla-digbench/recursified_ps4-ll.c`, `recursified_nla-digbench/recursified_sqrt1.c`.
Losses: `nla-digbench-scaling/geo1-ll2_valuebound100.c`.

settled, nla-digbench-scaling: 16/20 answered.
settled, nla-digbench: 15/20 answered.
settled, recursified_nla-digbench: 15/20 answered.

baseline timeout terminal phases: 10 base, 9 step.
next timeout terminal phases: 9 base, 10 step.
finite timeout terminal phases: 11 base, 2 step.
settled timeout terminal phases: 13 base, 1 step.

The following cells give `verdict@last-bound / wall-seconds`. Bound 0
means preparation already settled the property. Main B/S are sums of
**completed solver** times for base/step, excluding walking, compilation,
and any unfinished solve. The terminal phase identifies the last work
entered, not necessarily the dominant cumulative cost (for example a
late base phase can follow many expensive completed steps). A TIMEOUT
therefore also charges its unreported unfinished work to that phase.
S = nla-digbench-scaling; N = nla-digbench; R = recursified_nla-digbench.

| Task | Expected | Main | Main B/S seconds | Main terminal phase | Next | Finite | Settled |
|---|---|---|---:|---|---|---|---|
| S/bresenham-ll_unwindbound100.c | true | TIMEOUT@31 / 60.006 | 17.851/1.932 | base | TIMEOUT@63 / 60.005 | TIMEOUT@63 / 60.005 | TIMEOUT@31 / 60.005 |
| S/cohendiv-ll_unwindbound1.c | true | TRUE@3 / 3.510 | 0.003/0.099 | base | TRUE@3 / 0.192 | TRUE@3 / 0.202 | TRUE@3 / 1.134 |
| S/divbin2_unwindbound5.c | true | TRUE@7 / 0.324 | 0.002/0.068 | base | TRUE@7 / 0.161 | TRUE@7 / 0.157 | TRUE@7 / 0.239 |
| S/divbin2_valuebound1.c | true | TRUE@0 / 0.259 | 0.000/0.000 | base | TRUE@0 / 0.143 | TRUE@0 / 0.150 | TRUE@0 / 0.235 |
| S/egcd2-ll_unwindbound100.c | true | TIMEOUT@3 / 60.006 | 0.101/0.127 | base | TIMEOUT@3 / 60.004 | TIMEOUT@3 / 60.003 | TIMEOUT@3 / 60.003 |
| S/fermat2-ll_valuebound20.c | true | TRUE@21 / 9.609 | 2.291/6.882 | base | TRUE@21 / 9.058 | TRUE@21 / 10.067 | TRUE@21 / 13.324 |
| S/freire1_valuebound20.c | true | TRUE@7 / 2.740 | 1.240/1.307 | base | TRUE@7 / 2.499 | TRUE@7 / 1.216 | TRUE@7 / 2.417 |
| S/geo1-ll2_valuebound100.c | false | FALSE@15 / 57.738 | 57.443/0.098 | base | FALSE@15 / 51.157 | FALSE@15 / 54.424 | TIMEOUT@15 / 60.003 |
| S/geo1-ll_valuebound1.c | true | TRUE@1 / 0.159 | 0.000/0.000 | base | TRUE@1 / 0.149 | TRUE@1 / 0.154 | TRUE@1 / 0.180 |
| S/geo1-ll_valuebound100.c | true | TRUE@1 / 0.183 | 0.001/0.000 | step | TRUE@1 / 0.154 | TRUE@127 / 53.265 | TRUE@1 / 0.164 |
| S/geo1-u2_unwindbound20.c | false | FALSE@1 / 0.173 | 0.003/0.000 | base | FALSE@1 / 0.154 | FALSE@1 / 0.146 | FALSE@1 / 0.191 |
| S/geo3-ll_valuebound100.c | true | TRUE@0 / 0.185 | 0.000/0.000 | base | TRUE@0 / 0.146 | TRUE@0 / 0.145 | TRUE@0 / 0.202 |
| S/hard-ll_valuebound100.c | true | TRUE@15 / 0.417 | 0.101/0.068 | base | TRUE@15 / 0.279 | TRUE@15 / 0.273 | TRUE@15 / 0.379 |
| S/knuth_unwindbound5.c | true | TRUE@1 / 3.802 | 3.610/0.001 | step | TRUE@1 / 2.011 | TRUE@7 / 2.153 | TRUE@1 / 2.944 |
| S/knuth_valuebound10.c | true | TRUE@0 / 0.177 | 0.000/0.000 | base | TRUE@0 / 0.148 | TRUE@0 / 0.147 | TRUE@0 / 0.206 |
| S/prod4br-ll_unwindbound10.c | true | TIMEOUT@7 / 60.004 | 9.086/0.094 | base | TIMEOUT@7 / 60.004 | TIMEOUT@7 / 60.003 | TIMEOUT@7 / 60.004 |
| S/ps3-ll_valuebound1.c | true | TRUE@3 / 0.202 | 0.001/0.049 | base | TRUE@3 / 0.218 | TRUE@3 / 0.153 | TRUE@3 / 0.313 |
| S/ps3-ll_valuebound20.c | true | TRUE@31 / 4.794 | 0.002/4.623 | base | TRUE@31 / 5.769 | TRUE@31 / 0.162 | TRUE@31 / 0.321 |
| S/ps4-ll_unwindbound5.c | true | TRUE@7 / 0.200 | 0.001/0.040 | base | TRUE@7 / 0.186 | TRUE@7 / 0.162 | TRUE@7 / 0.266 |
| S/ps5-ll_unwindbound5.c | true | TRUE@7 / 2.513 | 0.001/2.335 | base | TRUE@7 / 0.396 | TRUE@7 / 0.173 | TRUE@7 / 0.672 |
| N/bresenham.c | false | FALSE@1 / 0.159 | 0.001/0.000 | base | FALSE@1 / 0.148 | FALSE@1 / 0.153 | FALSE@1 / 0.210 |
| N/dijkstra-u.c | true | TRUE@0 / 0.176 | 0.000/0.000 | base | TRUE@0 / 0.144 | TRUE@0 / 0.148 | TRUE@0 / 0.208 |
| N/dijkstra.c | false | FALSE@1 / 0.185 | 0.001/0.000 | base | FALSE@1 / 0.162 | FALSE@1 / 0.171 | FALSE@1 / 0.231 |
| N/egcd-ll.c | true | TIMEOUT@23 / 60.004 | 11.910/43.419 | step | TIMEOUT@23 / 60.003 | TIMEOUT@23 / 60.003 | TIMEOUT@21 / 60.004 |
| N/egcd.c | false | FALSE@3 / 0.452 | 0.239/0.044 | base | FALSE@3 / 0.411 | FALSE@3 / 0.444 | FALSE@3 / 0.674 |
| N/egcd3-ll.c | true | TIMEOUT@7 / 60.004 | 0.350/0.768 | base | TIMEOUT@7 / 60.004 | TIMEOUT@7 / 60.003 | TIMEOUT@7 / 60.004 |
| N/egcd3.c | false | FALSE@1 / 0.161 | 0.002/0.000 | base | FALSE@1 / 0.159 | FALSE@1 / 0.156 | FALSE@1 / 0.218 |
| N/fermat1-ll.c | true | TIMEOUT@3 / 60.004 | 6.740/0.130 | base | TIMEOUT@3 / 60.004 | TIMEOUT@3 / 60.003 | TIMEOUT@3 / 60.004 |
| N/geo1-u.c | true | TRUE@0 / 0.150 | 0.000/0.000 | base | TRUE@0 / 0.146 | TRUE@0 / 0.152 | TRUE@0 / 0.195 |
| N/geo2-ll.c | true | TRUE@0 / 0.149 | 0.000/0.000 | base | TRUE@0 / 0.148 | TRUE@0 / 0.147 | TRUE@0 / 0.184 |
| N/geo2.c | false | FALSE@1 / 0.158 | 0.002/0.000 | base | FALSE@1 / 0.156 | FALSE@1 / 0.158 | FALSE@1 / 0.195 |
| N/geo3-ll2.c | false | TIMEOUT@3 / 60.003 | 24.309/0.030 | base | TIMEOUT@3 / 60.004 | TIMEOUT@3 / 60.003 | TIMEOUT@3 / 60.004 |
| N/hard.c | false | FALSE@1 / 0.149 | 0.002/0.000 | base | FALSE@1 / 0.159 | FALSE@1 / 0.154 | FALSE@1 / 0.202 |
| N/lcm1.c | true | TRUE@0 / 0.149 | 0.000/0.000 | base | TRUE@0 / 0.153 | TRUE@0 / 0.144 | TRUE@0 / 0.175 |
| N/lcm2.c | true | TRUE@0 / 0.146 | 0.000/0.000 | base | TRUE@0 / 0.153 | TRUE@0 / 0.149 | TRUE@0 / 0.170 |
| N/prodbin.c | false | FALSE@1 / 0.162 | 0.012/0.000 | base | FALSE@1 / 0.170 | FALSE@1 / 0.179 | FALSE@1 / 0.199 |
| N/ps2-ll.c | true | TIMEOUT@511 / 60.004 | 0.029/49.915 | step | TIMEOUT@511 / 60.004 | TIMEOUT@524287 / 60.004 | TIMEOUT@524287 / 60.003 |
| N/ps2.c | false | TIMEOUT@4095 / 60.004 | 0.206/39.432 | step | TIMEOUT@4095 / 60.004 | FALSE@46343 / 5.059 | FALSE@46343 / 6.862 |
| N/ps3-ll.c | true | TIMEOUT@127 / 60.003 | 0.008/27.645 | step | TIMEOUT@127 / 60.004 | TRUE@32769 / 3.455 | TRUE@32769 / 4.721 |
| N/ps4.c | false | FALSE@255 / 8.678 | 0.365/7.714 | base | FALSE@255 / 9.180 | FALSE@255 / 3.600 | FALSE@255 / 7.691 |
| R/recursified_cohendiv-ll.c | true | TIMEOUT@5 / 60.003 | 2.272/0.844 | base | TIMEOUT@5 / 60.003 | TIMEOUT@5 / 60.005 | TIMEOUT@5 / 60.003 |
| R/recursified_dijkstra-u.c | true | TRUE@0 / 0.151 | 0.000/0.000 | base | TRUE@0 / 0.158 | TRUE@0 / 0.149 | TRUE@0 / 0.154 |
| R/recursified_dijkstra.c | false | FALSE@1 / 0.173 | 0.001/0.000 | base | FALSE@1 / 0.179 | FALSE@1 / 0.167 | FALSE@1 / 0.174 |
| R/recursified_egcd-ll.c | true | TIMEOUT@25 / 60.004 | 11.576/33.435 | step | TIMEOUT@23 / 60.004 | TIMEOUT@25 / 60.003 | TIMEOUT@25 / 60.004 |
| R/recursified_fermat1-ll.c | true | TIMEOUT@3 / 60.004 | 6.400/0.078 | base | TIMEOUT@3 / 60.004 | TIMEOUT@3 / 60.004 | TIMEOUT@3 / 60.003 |
| R/recursified_fermat1.c | false | FALSE@1 / 0.681 | 0.239/0.000 | base | FALSE@1 / 0.423 | FALSE@1 / 0.780 | FALSE@1 / 0.415 |
| R/recursified_fermat2.c | false | FALSE@1 / 0.183 | 0.035/0.000 | base | FALSE@1 / 0.197 | FALSE@1 / 0.299 | FALSE@1 / 0.196 |
| R/recursified_geo1-ll2.c | false | FALSE@3 / 0.726 | 0.551/0.026 | base | FALSE@3 / 0.905 | FALSE@3 / 1.627 | FALSE@3 / 0.891 |
| R/recursified_geo1-u.c | true | TRUE@0 / 0.142 | 0.000/0.000 | base | TRUE@0 / 0.153 | TRUE@0 / 0.220 | TRUE@0 / 0.153 |
| R/recursified_geo2-ll.c | true | TRUE@0 / 0.145 | 0.000/0.000 | base | TRUE@0 / 0.151 | TRUE@0 / 0.214 | TRUE@0 / 0.156 |
| R/recursified_geo2.c | false | FALSE@1 / 0.149 | 0.002/0.000 | base | FALSE@1 / 0.156 | FALSE@1 / 0.233 | FALSE@1 / 0.161 |
| R/recursified_lcm2.c | true | TRUE@0 / 0.231 | 0.000/0.000 | base | TRUE@0 / 0.182 | TRUE@0 / 0.225 | TRUE@0 / 0.155 |
| R/recursified_prod4br-ll.c | true | TIMEOUT@9 / 60.003 | 30.937/1.080 | base | TIMEOUT@9 / 60.003 | TIMEOUT@9 / 60.004 | TIMEOUT@9 / 60.004 |
| R/recursified_prodbin.c | false | FALSE@1 / 0.163 | 0.012/0.000 | base | FALSE@1 / 0.167 | FALSE@1 / 0.160 | FALSE@1 / 0.168 |
| R/recursified_ps2-ll.c | true | TIMEOUT@255 / 60.004 | 0.015/29.148 | step | TIMEOUT@255 / 60.003 | TIMEOUT@524287 / 60.003 | TIMEOUT@524287 / 60.004 |
| R/recursified_ps2.c | false | TIMEOUT@2047 / 60.004 | 0.102/29.647 | step | TIMEOUT@2047 / 60.003 | FALSE@46343 / 5.962 | FALSE@46343 / 6.022 |
| R/recursified_ps3-ll.c | true | TIMEOUT@63 / 60.004 | 0.005/18.027 | step | TIMEOUT@63 / 60.004 | TRUE@32769 / 3.352 | TRUE@32769 / 4.299 |
| R/recursified_ps4-ll.c | true | TIMEOUT@1023 / 60.003 | 0.044/55.419 | base | TIMEOUT@1023 / 60.005 | TRUE@32769 / 3.270 | TRUE@32769 / 4.300 |
| R/recursified_ps6.c | false | FALSE@33 / 16.063 | 0.334/15.461 | base | FALSE@33 / 15.969 | FALSE@33 / 19.237 | FALSE@33 / 18.661 |
| R/recursified_sqrt1.c | false | TIMEOUT@63 / 60.004 | 0.005/48.557 | step | TIMEOUT@63 / 60.004 | FALSE@23171 / 4.392 | FALSE@23171 / 4.118 |

Retain the finite-prefix rule: it answers 47/60 versus main's 41/60,
with six gains and no lost answers in this sample. The next-bound rule
adds no answers. The settled-step refinement retains the two early
induction proofs but loses `geo1-ll2_valuebound100.c`: main answers FALSE
in 57.738 seconds, while the refinement times out at 60.003 seconds in
the bound-15 base query. Its final result is 46 answers with six gains and
one loss, so it fails the requested no-loss condition. This is a near-cap
base-solver observation, not evidence that the step itself stalled there.

The retained rule has a substantial performance tradeoff despite losing
no answers here. `geo1-ll_valuebound100.c` changes from an induction proof
at bound 1 in 0.183 seconds to complete base unwinding at bound 127 in
53.265 seconds. `knuth_unwindbound5.c` also moves from induction to base
completion. On the 41 tasks both main and the retained rule answer,
summed wall time rises from 116.666 to 152.215 seconds. Across all tasks,
including the six newly answered timeouts, it falls from 1,256.741 to
957.751 seconds. The choice follows the measured answer-retention
criterion; the large finite-loop regression is a concrete risk for the
full benchmark-box comparison, not a claimed uniform speed improvement.

## Regression and native validation

The nonlinear safe and false regressions now use `__VERIFIER_assume`, not
an external abort call, and cover an assumed input bound of 20. The safe
test requires complete base unwinding at bound 31 without a step solve; the
false twin still exposes the signed overflow after two iterations. Their
expectations explicitly check the new scheduling path.

The new finite-loop regression limits the base to bound two. A state
machine alternates 0 and 5, while its candidate interval admits 2 and 3.
Only state 3 would overflow. A first step would be inconclusive (2 leads
to 3); finite-base priority defers it. Two-step induction then proves
safety at the final configured bound. A missing final-bound exception
would defer that proof and return UNKNOWN.
The existing unbounded sign-alternation regression separately
checks that an unbounded cut continues to receive induction immediately.
Both tests become UNKNOWN when the step is disabled.

| Test | Main 32-bit | Finite 32-bit | Main 64-bit | Finite 64-bit |
|---|---|---|---|---|
| kinduction_nonlinear_assert_safe | TRUE@31 / 6.525 | TRUE@31 / 0.155 | TRUE@31 / 6.483 | TRUE@31 / 0.154 |
| kinduction_nonlinear_assert_false | FALSE@3 / 0.222 | FALSE@3 / 0.156 | FALSE@3 / 0.222 | FALSE@3 / 0.154 |
| kinduction_overflow_finite_last_bound | TRUE@2 / 0.148 | TRUE@2 / 0.154 | TRUE@2 / 0.154 | TRUE@2 / 0.159 |
| kinduction_overflow_safe | TRUE@1 / 0.147 | TRUE@1 / 0.147 | TRUE@1 / 0.146 | TRUE@1 / 0.151 |

The two 32-bit no-step controls return UNKNOWN at bound 2 (finite loop)
and bound 7 (unbounded loop). The full ctest run below includes all
four regressions and their two pointer-width variants.

Requested ctest halves, each under the 295-second external limit,
with `TMPDIR` in scratch and CPUs 60–69:

```text
-I 1,,2
100% tests passed, 0 tests failed out of 2512
vereda    = 1361.11 sec*proc (2512 tests)
Total Test time (real) = 139.57 sec
Skipped: 5

-I 2,,2
100% tests passed, 0 tests failed out of 2511
vereda    = 1560.42 sec*proc (2511 tests)
Total Test time (real) = 159.77 sec
Skipped: 6

```

Total: 5,012 passed, 11 skipped, 0 failed across 5,023 registered runs.
Both halves finish normally; neither hits the external timeout.

Five existing false regressions also needed scheduling-expectation updates.
Their required FAILED verdicts remain unchanged. The old expectations
required step-solving messages (or a pointer-transition rejection) that
the finite-base path no longer visits. Both 32- and 64-bit before/after
controls still find the same base overflows:

| Test | Main and retained rule, both widths |
|---|---|
| kinduction_malloc_overflow_false | FALSE at bound 6 |
| kinduction_overflow_false | FALSE at bound 5 |
| kinduction_overflow_reach_error_false | FALSE at bound 5 |
| kinduction_string_object_false | FALSE at bound 5 |
| kinduction_string_difference_escape_false | FALSE at bound 5 |

All five were also rebuilt natively with ASan/UBSan and deterministic
builtin definitions; each reports its intended signed-integer overflow.

Native clang builds use address and undefined-behavior sanitizers with
recovery disabled. The nonlinear safe test runs all inputs 0 through 20
cleanly. The false twin at input 2 reports the intended signed overflow.
The sign-alternation test and finite state machine finish cleanly (256
iterations for the nondet loop, 1,000 for the finite loop). Leak detection is disabled because this
environment prevents LeakSanitizer's ptrace operation; ASan and UBSan
remain enabled. Native runs use the host's 64-bit ABI.

Follow-up issues: nonlinear reachable-base solving; induction through unbounded or recursified cuts; timed proof retention for large finite loops outside this sample; the full benchmark-box comparison.
