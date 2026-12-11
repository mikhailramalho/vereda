# Combinations: constant-trip unrolling versus independent progress

Issue #1416 asks for measurements and a choice of direction, with no verifier
change. This survey measures origin/main at `4efb5fc4bc727758a0f6e8c73dcf082d9fa4fcba`
and a temporary constant-trip experiment. The experiment is reverted before
delivery; it is not a proposed implementation.

## Scope and method

The local SV-Benchmarks checkout is `7512b3bc770334ca27c143bcdcc85ca3d15b79da`.
The conceptual glob in the issue expands to **30**, rather than 25, YAML files:
`pals_lcr.N.1.ufo.BOUNDED-2N.pals+Problem12_labelLL.yml`, with N=3 through 8
and LL in {01,02,04,05,09}. All specify ILP32 and expected false for
`unreach-call.prp`. The 25 stalled cases are N=4 through 8; the five N=3
cases are retained as supplemental measurements. No matching case was discarded.

Every benchmark invocation has a 60-second wall limit including compilation,
IR preparation, walking, solving, trace printing, and witness generation.
At most ten benchmark processes run concurrently, with CPU affinity inherited
from `taskset -c 20-39`. Timed-out process groups are killed and reaped.
Hardware: Intel Xeon E5-2698 v4, 2.20 GHz; LLVM/clang 23.1.6,
camada 0.27, Bitwuzla 0.11.1. These are single measurements, not confidence
intervals. Before and after use the same task list and concurrency limit.

The controller reads each YAML's data model and passes `-m32` for ILP32 or
`-m64` for LP64 to the front end, together with
`--property-file ../properties/unreach-call.prp`. The property-file
defaults enable incremental BMC, unlimited k steps and a step of two.
Witness outputs have separate paths per run (the first target baseline batch
used the default `witness.yml`; only its five completed N=3 cases wrote one).

Times below are wall seconds. Walk and solve are the verifier's reported
phase times, summed across bounds. A timeout leaves its current phase
unfinished: reported phase totals alone are **censored**, not the phase's
total cost. Tables identify that phase explicitly. Residual time includes
the unfinished phase, compilation, preparation where not separately reported,
trace/witness work, and process overhead. An unfinished query is never counted
as a zero-cost solve. Walk time includes any feasibility queries made inside
the walker.

## Options measured

* **Main:** unchanged combined task and default flags.
* **Multi:** unchanged task plus `--multi-property`.
* **Constant:** temporary change described below, otherwise default flags.
* **Independent main1:** a scratch copy changes only the final dispatcher to
  `int main() { return main1(); }`. This measures one independently scheduled
  half, rather than a claim scheduler that Vereda already implements.
* **Remove main2 claim:** one N=5/label01 scratch copy retains the dispatcher
  and both halves, but replaces `reach_error();abort();` by `abort();` only
  after the `int calculate_output(int);` declaration. The `assert` helper
  used by main1 is preserved. This isolates claim cost without removing the
  other half's walk.
* **Independent main2:** the same representative uses a scratch dispatcher
  that calls only `main2()`.
* **Nonincremental:** the unmodified representative with
  `--no-incremental-bmc`, to check whether that flag supplies the same effect.

The constant experiment gets SCEV's constant maximum backedge-taken count
for each loop and admits counts up to the existing `SmallConstantLoop=64`.
It changes the existing folded continuation condition from
`reached == entered && openClaims == claimsBefore` to
`(reached == entered && openClaims == claimsBefore) ||
(claimBackedges && i <= claimBackedges)`.
All surrounding conditions remain: incremental BMC, not a statically closed
loop, no explicit per-loop bound, and remaining shared fold budget.
It preserves every claim and unwinding obligation. A preliminary, narrower
experiment relaxed only the open-claim condition while retaining
`reached == entered`; its results are recorded separately.
The SV-COMP front-end's unlimited-k setting makes the existing shared
past-bound budget 1024. This experiment does not add a new CLI option or
claim a general-purpose instruction-cost bound for callees.

The independent-half scratch copies are measurement inputs, not new regression
tests. They retain the existing nondeterministic verifier builtins and
`reach_error` property target. No new C test or native deterministic oracle
is introduced.

## Measurements

### The 25 stalled tasks (N=4–8)

Totals below are sums of per-task times, not elapsed batch time. `R` is wall minus reported walk, solve and IR-preparation time. For timed-out runs it contains the unfinished phase; it is not all overhead.

| Option | Correct false answers / 25 | Wall | Reported walk | Reported solve | R | Timeout phase |
|---|---:|---:|---:|---:|---:|---|
| Main | 0 | 1500.096 | 145.862 | 2.833 | 1346.860 | 25 solve |
| Multi | 0 | 1500.209 | 145.435 | 133.452 | 1212.644 | 24 solve, 1 walk |
| Open-claim relaxation only | 0 | 1500.103 | 130.404 | 2.443 | 1363.407 | 25 solve |
| Constant | 25 | 14.735 | 0.572 | 0.780 | 9.455 | none |
| Independent main1 | 25 | 24.848 | 0.369 | 13.032 | 9.516 | none |

All main runs stop at k=7 after visiting 1,3,7. Their median completed walk is 5.483 s. The 25 runs spend about 1347 s beyond their reported completed walk/solve/preparation phases, predominantly in the unfinished bound-7 solver calls. No run reaches the late main1 bug. The multi runs generally stop at k=5; N=7/label01 reaches a new walk at k=7, and N=7/label04 reaches solving at k=7. It does not create independent bound schedules.

Constant answers every task at k=1. Its walk is the full main1 constant-trip loop plus only the first bounded visit of main2. The following table measures the added initial walk against main at k=1 (medians over the five labels), rather than comparing it with main’s already expensive accumulated walk through k=7.

| N / rounds | Main k=1 walk | Constant k=1 walk | Added initial walk | Constant solve | Independent main1 total walk / solve |
|---|---:|---:|---:|---:|---:|
| 3 / 6 | 0.010 | 0.011 | +0.001 | 0.007 | 0.003 / 0.009 |
| 4 / 8 | 0.011 | 0.012 | +0.001 | 0.010 | 0.004 / 0.045 |
| 5 / 10 | 0.012 | 0.015 | +0.003 | 0.023 | 0.007 / 0.063 |
| 6 / 12 | 0.012 | 0.018 | +0.006 | 0.026 | 0.010 / 0.117 |
| 7 / 14 | 0.012 | 0.023 | +0.011 | 0.025 | 0.015 / 0.135 |
| 8 / 16 | 0.016 | 0.046 | +0.030 | 0.073 | 0.037 / 2.248 |

Independent main1 finds all 25 counterexamples while the other half can remain undecided. Its bound sequences are 1,3,7,9 (N=4), 1,3,7,11 (N=5), 1,3,7,13 (N=6), 1,3,7,15 (N=7), and 1,3,7,15,17 (N=8). This is evidence for structural decomposition, not a measurement of an implemented independent-claim scheduler. The existing dispatcher selects either half using an unconstrained integer, so every main1 counterexample is feasible in the original program. A false answer needs only that half; a true answer would still require both halves and all relevant obligations.

### Representative controls: N=5, label01

| Control | Verdict and wall / reported walk / reported solve | Bounds |
|---|---|---|
| Main | Ts 60.003/5.400/0.063+ | 1,3,7 |
| Multi | Ts 60.006/5.376/1.521+ | 1,3,5 |
| Constant | F 0.568/0.015/0.023 | 1 |
| Remove only main2 reach_error | F 13.105/12.534/0.068 | 1,3,7,11 |
| Independent main1 | F 0.517/0.007/0.063 | 1,3,7,11 |
| Independent main2 | Ts 60.003/4.289/30.335+ | 1,3,5,7 |
| --no-incremental-bmc | Tw 60.004/0.000+/0.000 | one unbounded walk |

Removing main2’s reach_error preserves main1’s assert helper and the dispatcher. Its walks at k=1,3,7,11 cost 0.010, 0.596, 4.303, 7.625 s; solves cost 0.007, 0.001, 0.052, 0.008 s. This control directly exposes the hard claim as the obstruction, while showing the substantial cost of continuing to walk the other half. Independent main2 spends 30.098 s solving at k=5 and is still solving k=7 when stopped. The nonincremental flag walks main2 through iteration 49 before timeout, never reaching the driver’s property-solving phase; it is not equivalent to completing only the finite loop. Its unreported 60-second walk must not be read as zero work. No blanket --unwind policy is inferred from this control.

### Individual target results

`F` is the expected false answer; `S` is true; `Ts`/`Tw` are timeouts during driver solving/walking. Each cell is `verdict wall/walk/solve` in seconds. `+` means that phase was unfinished and its displayed number includes only earlier completed phases. N/LL expands to the full YAML basename given under Scope. N=3 rows are supplemental: main answers all five already; multi times out on all five. All constant and independent-main1 runs answer all 30 correctly.

| N/LL | Main | Multi | Constant | Independent main1 |
|---|---|---|---|---|
| 3/01 | F 5.783/5.179/0.065 | Ts 60.005/5.135/1.226+ | F 0.569/0.010/0.006 | F 0.472/0.003/0.009 |
| 3/02 | F 5.886/5.203/0.143 | Ts 60.012/5.075/1.455+ | F 0.568/0.010/0.007 | F 0.472/0.003/0.009 |
| 3/04 | F 5.782/5.143/0.065 | Ts 60.011/5.058/1.284+ | F 0.568/0.011/0.008 | F 0.471/0.003/0.009 |
| 3/05 | F 5.986/5.194/0.138 | Ts 60.007/8.750/2.332+ | F 0.569/0.011/0.006 | F 0.469/0.003/0.009 |
| 3/09 | F 5.681/5.074/0.069 | Ts 60.009/5.236/1.981+ | F 0.570/0.011/0.007 | F 0.469/0.003/0.009 |
| 4/01 | Ts 60.005/5.311/0.058+ | Ts 60.012/5.354/1.963+ | F 0.568/0.012/0.010 | F 0.517/0.004/0.046 |
| 4/02 | Ts 60.005/5.177/0.120+ | Ts 60.009/5.189/1.379+ | F 0.568/0.012/0.010 | F 0.520/0.004/0.045 |
| 4/04 | Ts 60.005/5.192/0.060+ | Ts 60.009/4.924/1.979+ | F 0.568/0.012/0.010 | F 0.516/0.004/0.045 |
| 4/05 | Ts 60.005/5.195/0.131+ | Ts 60.009/5.358/1.465+ | F 0.569/0.012/0.010 | F 0.517/0.004/0.045 |
| 4/09 | Ts 60.004/5.225/0.066+ | Ts 60.012/5.170/1.511+ | F 0.567/0.012/0.010 | F 0.517/0.004/0.046 |
| 5/01 | Ts 60.003/5.400/0.063+ | Ts 60.006/5.376/1.521+ | F 0.568/0.015/0.023 | F 0.517/0.007/0.063 |
| 5/02 | Ts 60.003/5.489/0.149+ | Ts 60.005/5.074/1.673+ | F 0.567/0.015/0.023 | F 0.517/0.007/0.063 |
| 5/04 | Ts 60.003/5.316/0.070+ | Ts 60.005/5.456/1.651+ | F 0.569/0.015/0.023 | F 0.516/0.007/0.064 |
| 5/05 | Ts 60.003/5.408/0.154+ | Ts 60.006/5.437/1.502+ | F 0.567/0.015/0.023 | F 0.516/0.007/0.064 |
| 5/09 | Ts 60.003/5.564/0.077+ | Ts 60.016/5.417/1.143+ | F 0.569/0.014/0.022 | F 0.516/0.007/0.063 |
| 6/01 | Ts 60.004/5.376/0.056+ | Ts 60.004/5.299/1.566+ | F 0.569/0.018/0.025 | F 0.567/0.011/0.117 |
| 6/02 | Ts 60.005/5.483/0.116+ | Ts 60.010/5.201/1.378+ | F 0.568/0.018/0.026 | F 0.568/0.012/0.117 |
| 6/04 | Ts 60.004/5.403/0.059+ | Ts 60.007/5.088/1.879+ | F 0.567/0.018/0.026 | F 0.569/0.009/0.117 |
| 6/05 | Ts 60.004/5.315/0.166+ | Ts 60.021/5.094/1.974+ | F 0.566/0.019/0.026 | F 0.567/0.010/0.117 |
| 6/09 | Ts 60.003/5.273/0.063+ | Ts 60.009/5.584/1.778+ | F 0.567/0.018/0.025 | F 0.566/0.010/0.117 |
| 7/01 | Ts 60.004/7.024/0.065+ | Tw 60.004/5.242+/53.534 | F 0.566/0.024/0.025 | F 0.618/0.017/0.137 |
| 7/02 | Ts 60.003/7.223/0.150+ | Ts 60.005/5.398/1.701+ | F 0.616/0.023/0.025 | F 0.617/0.015/0.136 |
| 7/04 | Ts 60.003/5.676/0.067+ | Ts 60.006/12.261/40.729+ | F 0.567/0.023/0.024 | F 0.616/0.015/0.135 |
| 7/05 | Ts 60.003/5.652/0.183+ | Ts 60.005/8.584/2.231+ | F 0.566/0.024/0.025 | F 0.616/0.015/0.135 |
| 7/09 | Ts 60.003/5.521/0.098+ | Ts 60.008/5.256/1.282+ | F 0.568/0.023/0.025 | F 0.616/0.015/0.135 |
| 8/01 | Ts 60.004/5.830/0.078+ | Ts 60.009/5.441/2.105+ | F 0.668/0.045/0.073 | F 2.722/0.037/2.234 |
| 8/02 | Ts 60.004/7.840/0.263+ | Ts 60.010/5.212/1.728+ | F 0.668/0.046/0.073 | F 2.772/0.037/2.259 |
| 8/04 | Ts 60.003/6.915/0.102+ | Ts 60.011/5.373/1.962+ | F 0.667/0.046/0.073 | F 2.774/0.037/2.248 |
| 8/05 | Ts 60.006/6.945/0.280+ | Ts 60.006/5.277/1.790+ | F 0.666/0.046/0.073 | F 2.721/0.037/2.230 |
| 8/09 | Ts 60.004/7.109/0.139+ | Ts 60.004/8.370/2.028+ | F 0.666/0.047/0.072 | F 2.772/0.037/2.254 |

### Other ReachSafety-Combinations tasks: fixed sample of 60

The local `c/Combinations.set` contains `combinations/*.yml`. Select the YAML files with an unreach-call property, exclude all 30 target matches, sort by filename, and take `random.Random(1416).sample(others, 60)`. Both runs use that same list. All 60 selected YAMLs specify ILP32: 35 expected false, 25 expected true. No representative was chosen based on its run result.

Main: 21 FAILED, 4 SUCCESSFUL, 35 TIMEOUT; correct answers 25/60. Aggregate wall/walk/solve/R: 2475.344/375.328/948.501/1133.446 s.

Constant: 23 FAILED, 4 SUCCESSFUL, 33 TIMEOUT; correct answers 27/60. Aggregate wall/walk/solve/R: 2384.105/342.319/1090.431/939.441 s.

New answers: `pals_lcr.7.ufo.BOUNDED-14.pals+Problem12_label03`, `pals_lcr.7.ufo.BOUNDED-14.pals+Problem12_label07`. Lost answers: none. Wrong conclusive answers against YAML: none.

For the 25 tasks answered correctly by both, summed wall time is 375.148 → 324.170 s, walk 45.203 → 32.408 s, solve 296.984 → 268.508 s. This paired subset avoids comparing a completed phase with a timeout as if both were complete measurements.

There are individual slowdowns. Among tasks answered by both, the largest
wall increase is `gcd_3+newton_2_8`: 45.298 → 47.080 s, with unchanged
reported walk and solve increasing by 1.806 s. `gcd_1+newton_2_4` increases
32.708 → 34.101 s, again in solving. `square_8+soft_float_1-2a.c.cil`
increases 3.327 → 3.925 s (walk 0.039 → 0.042 s). These one-run numbers
should not be used to attribute solver variability to extra unrolling.

The largest apparent increase in reported walk is
`pc_sfifo_3.cil+token_ring.11.cil-2`, 6.060 → 13.605 s. Main times out
inside the k=7 walk without reporting that walk's time; constant completes
it and times out solving. Similarly, `Problem05_label44+token_ring.08.cil-1`
reports 14.627 → 21.733 s while changing from an unfinished walk to a
completed walk followed by solving. Those differences are censored progress,
not measured extra complete walk cost. A case with completed walks through
the same bounds is `Problem05_label45+token_ring.06.cil-2`: 16.401 →
21.610 s through k=1,3,5,7, with both runs timing out solving. The sample
therefore supports the answer-count improvement, but does not establish
that every task's walk or solve gets cheaper.

| YAML basename (without .yml) | Expected | Main wall/walk/solve | Constant wall/walk/solve |
|---|---|---|---|
| `Problem05_label45+token_ring.01.cil-2` | unsafe | F 5.328/2.260/0.724 | F 2.775/1.229/0.333 |
| `pals_lcr.8.1.ufo.UNBOUNDED.pals+Problem12_label09` | unsafe | Ts 60.014/12.432/46.079+ | Ts 60.006/7.204/20.797+ |
| `Problem05_label45+token_ring.07.cil-2` | unsafe | F 5.777/2.615/0.802 | F 3.075/1.465/0.362 |
| `square_5+soft_float_1-2a.c.cil` | safe | Ts 60.012/0.010/0.000+ | Ts 60.005/0.007/0.000+ |
| `pc_sfifo_1.cil-2+token_ring.02.cil-1` | safe | Ts 60.012/10.992/41.205+ | Ts 60.006/11.282/44.002+ |
| `pals_lcr.5_overflow.ufo.UNBOUNDED.pals+Problem12_label09` | unsafe | Ts 60.012/5.378/0.114+ | Ts 60.006/7.553/26.587+ |
| `pals_lcr.6.ufo.BOUNDED-12.pals+Problem12_label02` | safe | Ts 60.010/8.385/0.276+ | Ts 60.005/2.568/5.080+ |
| `square_4+soft_float_2a.c.cil` | safe | Ts 60.008/0.008/0.000+ | Ts 60.004/0.004/0.000+ |
| `pc_sfifo_2.cil-1+token_ring.02.cil-1` | safe | Ts 60.007/10.441/39.723+ | Ts 60.004/10.253/36.619+ |
| `Problem05_label43+token_ring.13.cil-1` | unsafe | F 6.328/3.095/0.925 | F 3.422/1.732/0.417 |
| `pals_lcr.6.1.ufo.UNBOUNDED.pals+Problem12_label09` | unsafe | Tw 60.004/5.490+/50.598 | Ts 60.003/7.215/24.497+ |
| `Problem05_label42+token_ring.12.cil-1` | unsafe | F 6.078/2.940/0.618 | F 3.325/1.736/0.318 |
| `pals_lcr.7.ufo.BOUNDED-14.pals+Problem12_label03` | unsafe | Ts 60.003/8.837/0.130+ | F 46.657/2.824/42.662 |
| `pc_sfifo_3.cil+token_ring.11.cil-2` | safe | Tw 60.004/6.060+/38.887 | Ts 60.004/13.605/23.308+ |
| `Problem05_label45+token_ring.08.cil-2` | unsafe | F 5.979/2.676/0.865 | F 3.977/1.820/0.685 |
| `Problem05_label49+token_ring.05.cil-2` | unsafe | F 5.828/2.548/0.759 | F 3.628/1.630/0.467 |
| `Problem05_label43+token_ring.01.cil-2` | unsafe | F 5.379/2.265/0.813 | F 3.276/1.366/0.381 |
| `Problem05_label44+token_ring.08.cil-1` | unsafe | Tw 60.008/14.627+/38.754 | Ts 60.005/21.733/34.772+ |
| `Problem05_label48+token_ring.04.cil-1` | unsafe | Ts 60.006/19.937/24.386+ | Ts 60.005/15.326/17.838+ |
| `Problem05_label49+token_ring.10.cil-2` | safe | Ts 60.005/16.655/2.225+ | Tw 60.004/9.875+/47.106 |
| `gcd_2+newton_1_1` | safe | S 53.140/0.007/52.929 | S 35.956/0.004/35.769 |
| `pals_lcr.8.ufo.UNBOUNDED.pals+Problem12_label03` | unsafe | F 52.340/5.210/45.763 | F 37.309/3.130/32.874 |
| `Problem05_label42+token_ring.13.cil-2` | safe | Ts 60.004/19.207/1.785+ | Ts 60.004/12.506/0.757+ |
| `Problem05_label49+token_ring.15.cil` | unsafe | F 6.329/2.873/0.971 | F 3.423/1.742/0.369 |
| `Problem05_label47+token_ring.10.cil-2` | unsafe | Ts 60.003/16.273/1.640+ | Tw 60.003/10.338+/47.540 |
| `square_4+soft_float_4-2a.c.cil` | safe | Ts 60.003/0.005/0.000+ | Ts 60.003/0.006/0.000+ |
| `Problem05_label43+token_ring.10.cil-1` | unsafe | F 5.427/2.425/0.854 | F 3.172/1.545/0.391 |
| `pals_lcr.4.ufo.UNBOUNDED.pals+Problem12_label00` | unsafe | F 55.556/5.142/48.976 | F 54.722/3.388/50.325 |
| `pals_lcr.5.1.ufo.UNBOUNDED.pals+Problem12_label01` | unsafe | Ts 60.004/9.233/24.386+ | Ts 60.003/7.905/18.519+ |
| `Problem05_label45+token_ring.06.cil-2` | safe | Ts 60.004/16.401/15.870+ | Ts 60.003/21.610/21.436+ |
| `Problem05_label46+token_ring.04.cil-2` | unsafe | F 3.026/1.382/0.424 | F 3.074/1.380/0.441 |
| `Problem05_label46+token_ring.01.cil-1` | safe | Tw 60.005/12.603+/39.676 | Tw 60.004/12.956+/41.497 |
| `pc_sfifo_1.cil-2+token_ring.05.cil-1` | safe | Ts 60.004/8.958/38.420+ | Ts 60.005/9.122/37.293+ |
| `Problem05_label42+token_ring.04.cil-1` | safe | Ts 60.005/14.502/16.625+ | Ts 60.004/14.897/17.481+ |
| `pc_sfifo_2.cil-1+token_ring.08.cil-1` | safe | Ts 60.006/7.708/10.451+ | Ts 60.005/8.078/10.574+ |
| `Problem05_label43+token_ring.06.cil-2` | safe | Ts 60.006/16.640/18.893+ | Ts 60.005/17.203/19.900+ |
| `Problem05_label49+token_ring.12.cil-1` | unsafe | F 3.275/1.669/0.366 | F 3.375/1.704/0.380 |
| `Problem05_label42+token_ring.04.cil-2` | unsafe | F 2.823/1.304/0.261 | F 2.972/1.394/0.277 |
| `gcd_1+newton_3_2` | safe | S 22.626/0.001/22.482 | S 23.321/0.001/23.161 |
| `pals_lcr.7.ufo.BOUNDED-14.pals+Problem12_label07` | unsafe | Ts 60.004/5.057/0.061+ | F 33.144/2.864/29.123 |
| `gcd_4+newton_1_6` | unsafe | F 5.630/0.001/5.462 | F 5.677/0.001/5.501 |
| `Problem05_label49+token_ring.06.cil-2` | safe | Ts 60.003/16.721/21.187+ | Ts 60.003/16.921/22.285+ |
| `square_1+soft_float_2a.c.cil` | unsafe | F 1.568/0.003/1.416 | F 1.618/0.005/1.461 |
| `Problem05_label46+token_ring.05.cil-2` | unsafe | F 3.123/1.388/0.490 | F 3.072/1.381/0.439 |
| `gcd_3+newton_2_8` | unsafe | F 45.298/0.001/45.129 | F 47.080/0.001/46.935 |
| `pc_sfifo_2.cil-1+token_ring.11.cil-1` | unsafe | F 0.667/0.364/0.099 | F 0.617/0.346/0.092 |
| `gcd_1+newton_2_4` | safe | S 32.708/0.005/32.525 | S 34.101/0.005/33.946 |
| `pals_lcr.3.ufo.BOUNDED-6.pals+Problem12_label01` | safe | Ts 60.003/5.099/0.059+ | Ts 60.003/4.847/26.799+ |
| `Problem05_label45+token_ring.13.cil-1` | unsafe | F 3.726/1.820/0.497 | F 3.924/1.984/0.598 |
| `pals_lcr.4.1.ufo.UNBOUNDED.pals+Problem12_label09` | unsafe | Ts 60.004/7.353/32.743+ | Ts 60.003/7.585/35.676+ |
| `pals_lcr.8_overflow.ufo.UNBOUNDED.pals+Problem12_label01` | unsafe | Ts 60.003/7.261/17.121+ | Ts 60.004/7.770/20.965+ |
| `square_8+soft_float_1-2a.c.cil` | safe | S 3.327/0.039/3.146 | S 3.925/0.042/3.690 |
| `pals_lcr.7.ufo.BOUNDED-14.pals+Problem12_label02` | safe | Ts 60.005/5.022/0.152+ | Ts 60.004/2.701/16.909+ |
| `pals_lcr.8_overflow.ufo.UNBOUNDED.pals+Problem12_label09` | unsafe | Ts 60.005/7.249/30.387+ | Ts 60.003/7.285/31.032+ |
| `pals_lcr.5_overflow.ufo.UNBOUNDED.pals+Problem12_label05` | unsafe | Ts 60.004/3.071/0.111+ | Ts 60.004/3.131/0.114+ |
| `gcd_2+newton_2_4` | safe | Ts 60.004/0.006/45.090+ | Ts 60.004/0.006/45.649+ |
| `gcd_3+newton_3_1` | safe | Ts 60.004/0.005/25.851+ | Ts 60.004/0.005/26.066+ |
| `Problem05_label40+token_ring.08.cil-1` | unsafe | Ts 60.004/19.875/27.419+ | Ts 60.003/20.120/27.671+ |
| `pals_lcr.6.ufo.UNBOUNDED.pals+Problem12_label00` | unsafe | F 33.862/3.170/29.688 | F 33.353/3.377/28.896 |
| `Problem05_label46+token_ring.13.cil-2` | safe | Ts 60.004/12.624/1.213+ | Ts 60.003/12.606/1.369+ |

## Limits

The ESBMC timing in the issue was not re-measured here. Answers were checked
against each task's expected verdict; witnesses were not validated. All
experimental code was reverted and the vereda suite passes on the unchanged
source.

## Recommendation

Choose a deterministic small constant-trip completion policy as the first
direction for #1416. The measured option answers all 25 stalled cases at
k=1 for 0.572 s of total walking and 0.780 s of total solving; added initial
walk is 1–30 ms at the group medians. It also retains all 25 answers in the
60-task sample and adds two. The experiment shows that relaxing only the
open-claim test is insufficient: completion must also tolerate the changed
path guard while preserving every claim. This is a recommendation for the
next implementation decision, not a verifier change in this deliverable.

Keep explicit user bounds and unwinding obligations authoritative. Choose
the trip/work limits deliberately, including nested loops and callees;
the experimental limit of 64 backedges with the existing shared budget is
not a validated instruction-cost model. A finite-loop policy must retain
all intermediate checks and must leave an obligation whenever it stops
short. No guessed safety answer, time-based switch, or discarded claim is
needed for the measured benefit.

Independent claim progress across bounds is a useful broader direction:
the main1-only controls answer all 25 while main2 remains undecided. It
requires a new scheduling/decomposition mechanism and careful treatment of
shared state, entry guards and obligations. Existing `--multi-property`
does not implement it. Defer that mechanism rather than treating the flag
as a solution to this issue. Neither globally unbounded walking nor
removing a claim from the production task is the recommended option.

Follow-up issues: #1416 stays open for choosing the completion policy and its limits (nested loops and callees included). Independent progress of the claims of separate program halves across bounds is a separate mechanism, deferred until that choice.
