# Combinations and product-lines at 60 seconds (#1384)

Twenty tasks time out on main at revision `4eba5dbe2` under
`--incremental-bmc --k-induction`: ten ProductLines and ten Combinations.
Expected verdicts come from each task's YAML unreach-call entry. All tasks
use ILP32 and LLVM 23 clang, with `gnutimeout -s KILL 60` enforcing the
measurement limit. Times are development-machine measurements and need
confirmation on the benchmark machine.

| Cause | Tasks | Expected verdict | Where the time goes |
|---|---:|---|---|
| Missing pump/water correlation | 10 | true | Repeated inconclusive steps and growing base queries, through hundreds of bounds |
| Earlier square claim blocks a later float violation | 8 | false | Base solve at k = 1; induction never starts |
| Constant-trip pals loop cut before the bug, with an ECA claim still open | 2 | false | About 20 s walking k = 7, then its base solve until killed |

## Measurements

All twenty executions time out. The elapsed time including the front end
is between 60.003 and 60.005 seconds. The following table sums completed
verifier timers across the ten pump tasks. Every completed inductive step
is inconclusive.

| Phase | Total seconds across ten pumps |
|---|---:|
| IR preparation | 0.101 |
| Base walk | 40.161 |
| Base solve | 138.200 |
| Inductive-step walk | 96.252 |
| Inductive-step solve | 319.071 |

The per-task table also sums completed timers, in seconds. An unfinished
solve has no final timer line, so its duration is absent from the sum.
In particular, 0.000 in a square task's solve column means that no solve
completed, while the last-phase column identifies the pending query.
The square tasks spend essentially the whole limit after the first solve
message. For pals, approximately 38 seconds remain after completed timers;
that includes the unfinished base solve and unreported overhead.

Task names are relative to the benchmark C collection. BW/BS means base
walk/solve; SW/SS means inductive-step walk/solve. Pump steps are for the
scenario's `test` loop. The last column gives the active bound and phase,
and the last completed inconclusive step where applicable.

| Task | YAML | IR | BW / BS | SW / SS | Last bound and phase |
|---|---|---:|---:|---:|---|
| `product-lines/minepump_spec1_product57.cil.c` | true | 0.010 | 2.651 / 17.542 | 12.510 / 26.811 | k = 495, base solve; last inconclusive step 493 |
| `product-lines/minepump_spec1_product58.cil.c` | true | 0.010 | 2.566 / 16.340 | 12.202 / 28.411 | k = 495, after base, before next step; last inconclusive step 493 |
| `product-lines/minepump_spec1_product59.cil.c` | true | 0.010 | 4.447 / 15.070 | 11.202 / 28.946 | k = 397, step solve; last inconclusive step 395 |
| `product-lines/minepump_spec1_product60.cil.c` | true | 0.010 | 3.732 / 13.249 | 7.332 / 32.889 | k = 363, step solve; last inconclusive step 361 |
| `product-lines/minepump_spec2_product49.cil.c` | true | 0.010 | 5.136 / 13.624 | 10.008 / 30.712 | k = 417, base solve; last inconclusive step 415 |
| `product-lines/minepump_spec2_product50.cil.c` | true | 0.010 | 4.960 / 12.600 | 9.787 / 32.143 | k = 415, base solve; last inconclusive step 413 |
| `product-lines/minepump_spec2_product51.cil.c` | true | 0.010 | 3.418 / 11.816 | 8.394 / 35.984 | k = 321, base solve; last inconclusive step 319 |
| `product-lines/minepump_spec2_product52.cil.c` | true | 0.009 | 3.776 / 14.505 | 6.701 / 34.780 | k = 345, after base, before next step; last inconclusive step 343 |
| `product-lines/minepump_spec2_product57.cil.c` | true | 0.011 | 4.869 / 12.071 | 9.146 / 33.596 | k = 381, base solve; last inconclusive step 379 |
| `product-lines/minepump_spec2_product58.cil.c` | true | 0.011 | 4.606 / 11.383 | 8.970 / 34.799 | k = 373, base solve; last inconclusive step 371 |
| `combinations/pals_lcr.4.1.ufo.BOUNDED-8.pals+Problem12_label01.c` | false | 0.166 | 20.717 / 0.052 | 0.030 / 0.027 | k = 7, base solve; last inconclusive step 3 |
| `combinations/pals_lcr.5.1.ufo.BOUNDED-10.pals+Problem12_label02.c` | false | 0.168 | 21.368 / 0.117 | 0.037 / 0.036 | k = 7, base solve; last inconclusive step 3 |
| `combinations/square_4+soft_float_1-3a.c.cil.c` | false | 0.010 | 0.004 / 0.000 | not reached | k = 1, base solve |
| `combinations/square_4+soft_float_4-3a.c.cil.c` | false | 0.009 | 0.003 / 0.000 | not reached | k = 1, base solve |
| `combinations/square_5+soft_float_1-3a.c.cil.c` | false | 0.009 | 0.004 / 0.000 | not reached | k = 1, base solve |
| `combinations/square_5+soft_float_4-3a.c.cil.c` | false | 0.009 | 0.004 / 0.000 | not reached | k = 1, base solve |
| `combinations/square_6+soft_float_1-3a.c.cil.c` | false | 0.010 | 0.004 / 0.000 | not reached | k = 1, base solve |
| `combinations/square_6+soft_float_4-3a.c.cil.c` | false | 0.009 | 0.004 / 0.000 | not reached | k = 1, base solve |
| `combinations/square_7+soft_float_1-3a.c.cil.c` | false | 0.009 | 0.004 / 0.000 | not reached | k = 1, base solve |
| `combinations/square_7+soft_float_4-3a.c.cil.c` | false | 0.009 | 0.004 / 0.000 | not reached | k = 1, base solve |

The old timeout list does not describe every current configuration.
Current main already contains the earlier cell thresholds, and the
selected pump logs have `waterLevel in [0,3)`. Widening thresholds remain
unchanged. The following additional observations were excluded from the
twenty confirmed timeouts.

| Revision | Task or configurations | Result | Bound | Verifier time |
|---|---|---|---:|---:|
| bd20445e2 | minepump_spec3_product33 | SUCCESSFUL | 1 | 0.026 s |
| 4eba5dbe2 | minepump spec1 products45,46,61,62; spec2 products37,38,53,54 | SUCCESSFUL for all eight | 1 | Not aggregated |

No optimization was implemented after diagnosing the missing correlation,
so there is no after-performance measurement or claimed speedup.

| Sample | Before | After |
|---|---|---|
| Ten pumps listed above | 10 timeouts at 60 s | No verifier change; not measured again |
| Eight square combinations listed above | 8 timeouts at 60 s | No verifier change; not measured again |
| Two pals combinations listed above | 2 timeouts at 60 s | No verifier change; not measured again |

A diagnostic run of square4 plus soft_float_1-3a with `--multi-property`
prints a counterexample in `main2` to the float claim, then continues
solving the remaining square claim and times out. A joined first query
therefore exposes the bug, but the run does not produce a completed
multi-property answer.

## Reduced tests and validation

`kinduction_pump_relation_safe.c` reduces the missing global-cell relation.
It uses verifier nondeterminism, `__VERIFIER_error`, and a defined
`reach_error` under the unreach-call property. Verification ends at bound 7
and the unresolved safe proof is marked KNOWNBUG. Its FAILED twin changes
one comparison in the deactivation branch.

| Test | Revision bd20445e2 | Revision 4eba5dbe2 | Native clang ASan+UBSan |
|---|---|---|---|
| safe | UNKNOWN through k = 7, 0.076 s | UNKNOWN through k = 7, 0.077 s; KNOWNBUG skipped | 4096 six-round input sequences, exit 0 |
| false | FAILED at k = 3, 0.026 s | FAILED at k = 3, 0.026 s | intended reach_error, exit 100 |

The native harness supplies every six-round sequence of the two Boolean
choices per round, then exits the loop. Each invocation resets the globals
by running the test's main again. Both files were compiled and linked with
clang using `-fsanitize=address,undefined -fno-sanitize-recover=all`. Neither
produced an address or undefined-behavior diagnostic. These finite runs do
not prove unbounded safety. Complete finite-state enumeration and the
preservation argument below establish the safe transition's closure.

| Ctest selection | Test entries | Passed | Skipped | Failed | Elapsed seconds | Aggregate test seconds |
|---|---:|---:|---:|---:|---:|---:|
| Two pump reductions | 2 | 1 | 1 | 0 | 2.12 | 0.55 |
| First alternating partition | 2445 | 2440 | 5 | 0 | 116.22 | 1137.40 |
| Second alternating partition | 2444 | 2438 | 6 | 0 | 136.63 | 1335.32 |
| Both alternating partitions | 4889 | 4878 | 11 | 0 | 252.85 | 2472.72 |

The safe reduction is among the second partition's skips. No
nontermination benchmark was run. Reuse for #1372 needs separate checked
lasso or transition validation. ECA regressions and full-set performance
also remain to be measured.

## Why more bounds do not prove these pumps

The ten selected product-lines tasks are minepump spec1 and spec2 variants.
Their logs propose only scalar global ranges, including `waterLevel in
[0,3)`, `pumpRunning in [0,2)` and `systemActive in [1,2)`. Every completed
inductive step is inconclusive; the base and step keep growing. The upper
water bound from the earlier cell-threshold survey is already present.

The low-water control in these variants deactivates a running pump when
`waterLevel != 0`. A round first optionally raises the water, saturating at
2, then a running pump lowers it, then the control runs. Starting the pump
requires water 2. At reachable round headers, water is between 0 and 2,
the pump is either off or on, and a running pump implies water level 2.

Initially the pump is off. When it starts, water is 2. In the next round
optional water rise cannot increase 2, pumping lowers it to 1, and the
low-water control turns the pump off. This preserves the relation.
Optional methane-alarm control can prevent activation; it cannot
invalidate that argument.

Scalar ranges also admit `(waterLevel, pumpRunning) = (0, 1)`. With no
water rise, pumping cannot lower water, and the low-water control does not
turn the pump off. In spec1 the arbitrary state can survive any number of
rounds with methane clear, then fail when methane becomes critical. In
spec2 it can similarly wait before two consecutive critical-and-running
observations fail the monitor. No finite induction depth excludes that
path: the relation is missing from the hypotheses. The scenario's
`splverifierCounter` is initialized to zero and never incremented, so
complete unwinding does not rescue the base case.

The reduced safe test has exactly four reachable header states:
`(0,0)`, `(1,0)`, `(2,0)`, `(2,1)`. Exhausting its finite transition graph
confirms closure after three frontier rounds. Its FAILED twin changes the
deactivation condition to `water == 0`; `(1,1)` becomes reachable and the
third round can reach the error. A fix must preserve that distinction.

## Why a new mechanism is needed

A sound scalar range for either cell cannot exclude `(0,1)` without
excluding reachable individual values. Changing widening thresholds cannot
supply the missing correlation. The existing recurrence, difference and
path-equality producers do not propose this relation across the two global
cells; the candidate logs contain no such relation. Reordering checks
cannot make an inductively false hypothesis true either.

The candidate consumer can already express a sufficient affine range,
`waterLevel - 2*pumpRunning in [0,3)`, together with the scalar ranges.
What is missing is a general producer that derives and preserves
relations between mutable global cells through calls and branch joins.
Adding pump-specific coefficients or enumerating arbitrary small
coefficients would be a heuristic. A general relational transfer and
summary mechanism requires new analysis rather than a correction to the
existing scalar transfer. No exact implementation within the change's
scope was established.

The existing `explicitStates` safety shortcut is another possible reuse
point, but it does not solve these models. Its default-enabled recognizer
requires one unnested entry loop, one nondeterministic input call there,
and one read per iteration; these pumps have several independent calls.
Its additional arithmetic mode requires no global objects and exactly one
literal-state phi, whereas water is a mutable global updated with add/sub.
Enabling the shortcut or inlining calls is therefore insufficient.
Extending its input-word exploration and certifying finite arithmetic for
joint global states is an alternative mechanism that may be preferable
to exporting invariants. It must explore independent choices independently,
retain the abstract-input restrictions, handle poison and overflow
semantics, and decline unsupported transitions without claiming exhaustive
coverage.

## Relational state design and proof obligations

A finite relational state domain for dependent scalar cells is one exact
route. Build dependency components from loads, stores and branch guards,
including reachable direct callees. Track joint states, retain correlation
at control-flow joins, and compute loop and call-summary closure. Unknown
writes, escaping addresses and unmodeled calls must conservatively forget
all affected relationships. Represent full machine-width values and
wrapping operations rather than substituting mathematical arithmetic.
Exploration must not be bounded by elapsed time or sampled executions,
and a partial closure must not be accepted as an invariant.

For this pump, the discovered four-state relation can be exported using
the existing affine-range candidate representation: with the scalar
ranges, `waterLevel + 3*pumpRunning in [0,3) or [5,6)` identifies exactly
those four states. Its simpler consequence `waterLevel - 2*pumpRunning in
[0,3)` suffices as well. Export only a checked candidate: the existing
reachable base checks and every relevant inductive step must establish
entry and preservation before any proof uses it. Keep candidate identity,
retirement and retained-step invalidation rules intact. Candidate discovery
must not add hypotheses directly to the reachable base case.

The unresolved engineering questions are how to represent large joint
sets symbolically and how to share relational callee summaries without
Cartesian explosion. The ECA cost noted for the held threshold follow-up
makes an indiscriminate all-pairs expansion inappropriate. Before adopting
this design, validate the pump variants, their false siblings, ECA controls,
aliased writes, and signed wrapping. Reuse of the relation in nontermination
must go through its own checked transition or lasso obligations; a safety
invariant alone is not a nontermination witness.

## Combinations designs

The square/soft-float cases stall in a sequential base query at k = 1.
A joined query can expose the later violated property, but making all
queries joined is not a justified blanket fix: `solver.cpp` documents
regressions in early failures and multi-check UNSAT proofs. An exact
scheduling design would retain separate query strategies and isolate
their solver and model state. It must preserve violation witnesses and
distinguish one-answer mode from all-property reporting. That mechanism
is independent of the pump relation producer.

The pals/Problem12 cases have another obstruction: a bug after several
rounds of a constant-trip loop is unavailable at an earlier cut bound,
where an ECA query blocks progress. Joining claims at that earlier bound
cannot reveal a counterexample absent from its formula. Extending exact
constant-trip handling to bodies with open checks, or an exact independent
base/step schedule, needs its own design and regression measurements.

Follow-up issues: #1580 (relations between global cells, the minepump tasks), #1415 (a claim the solver cannot finish blocks a later violated one, the square/soft-float tasks), #1416 (constant-trip loops with open claims, the pals tasks), #1372 (non-termination).
