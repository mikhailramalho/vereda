# Affine retries and nested loop transitions (#1669)

## Diagnosis

The comparison binary and the unmodified local build both identify themselves
as `5d1c93fda`. The affine producer originates in `7b18de8a6` (#1642).
The earlier base-prefix screening in that change is already present; this
regression is not an absence of initiation checks.

On `pc_sfifo_3.cil+token_ring.07.cil-2`, the original family submits 612
prefix checks. They take about 0.17 seconds and refute 307 proposals. The
remaining 305 proposals restart the steps at k=1. The original fifo step
had already held after its scalar inner-loop refinement. With affine claims
installed, inner-header refinement checks correlations across an arbitrary
inner iteration and its exits. Individual refutation/rebuild rounds then
take seconds, while the walks still take only hundredths of a second.
The reachable base never gets its next opportunity at bound 3.

`Problem05_label45+token_ring.04.cil-2` has the same extra-work pattern,
after a substantially more expensive ordinary ECA step. Its original prefix
screen submits 887 checks, refutes 503, and takes about 0.11 seconds.
Candidate generation and prefix checking are small compared with the
expanded step's obligations. The public candidate log prints expressions
without their headers, so repeated expressions at different headers must
not be mistaken for duplicate candidate identities.

The original producer applies local writer pairs at every eligible reachable
loop header. In a nested step, one-iteration header correlations do not supply
an inner-loop exit summary. The consumer correctly refutes them, but repeatedly
rebuilds and rechecks the remaining hypotheses after those refutations.

Timing-only instrumentation of the unmodified producer and driver, with the
benchmark's witness flag, records the following. All raw proposals, including
their headers and coefficients, are in the query logs. The fifo family has
110 proposals each at `eval1` and `start_simulation1`, and 196 each at `eval2`
and `start_simulation2`. The ECA combination has 179 at `main1` and 354 each
at `eval` and `start_simulation`. Examples include `q_free-p_dw_pc in [0,2)`
and `c_dr_st-2*q_free in [0,3)`. These are wrapping 32-bit claims.

| Original query group | Fifo: calls / completed seconds | ECA combination: calls / completed seconds |
|---|---|---|
| Reachable-prefix initiation | 234 / 0.210 | 173 / 0.118 |
| Candidate entry/preservation | 339 / 55.362 | 27 / 12.946 |
| Safety property | 11 / 2.952 | 2 / 1.214 |

Each candidate group includes one query still running at the 60-second limit;
its unfinished time is excluded. Prefix models sweep other proposals, so 612
or 887 obligations need fewer actual queries. Fifo prefix queries take at
most 0.002 seconds individually; its longest completed candidate query takes
1.506 seconds. Repeated expanded-step rounds take 7.007, 7.991, 15.548 and
17.883 seconds. Drops include `q_free-p_dw_pc`, `q_free-c_dr_pc`, and
`fast_clk_edge+t`. In the ECA case, the first scalar checks `a9 in [16,19)`
and `a2 in [9,14)` take 5.649 and 5.601 seconds. After adding affine claims,
the retry is still rechecking the existing `a9` claim at the limit.
Entry and preservation are joined by the consumer; these timings describe
that combined obligation, not independently solved unmerged conjuncts.
A timing table recorded every completed or censored query, its phase-local
index, result and duration.

`--dump-smt-only` has no SAT feedback and cannot reproduce the solving run's
refinement order. Additional `--dump-smt-too` runs capture the actual retries:
the fifo's expanded inner-step formula is 138,340 bytes versus 55,311 with
the change; the ECA combination's retried first step is 4,998,549 bytes,
whereas the change keeps its original 2,590,419-byte first step and tests
the blocking step first. Only the changed runs reach the bound-3 base dump.
These dump/timing runs are separate from the paired performance table.

## Change and exact criteria

Restrict this finite global-cell family to loop components without nested
loops. For each outer loop, collect its own loop nest and loops in the
transitive callees of its body. If that collection contains another loop,
exclude all its headers from this producer, including descendant headers
in callees. Calling the enclosing function again is also excluded. The
decision depends on the CFG and direct call graph, with no elapsed-time
test, new candidate-count cap, or task-name selection. Globals, header
phis, and mixed templates use the same test. Independent flat loops remain
eligible even when another component has nesting.

This deliberately gives up new affine proposals that require nested-loop
exit reasoning. It does not claim that their invariants are false. Existing
scalar, recurrence, comparison and nested-exit relational producers remain
available. The pump loops needed by #1580 are flat and keep their original
affine family. No proof obligation or base-case safety query is weakened.

Retain the first guarded reachable header arrival as well as the latest
arrival used by prefix screening. A claim false at entry can become true
after one iteration; checking only the latest visit misses that exact
counterexample. Storage keeps two arrival batches per header and is freed
when the one-shot producer consumes it. Guarded failures are checked by the
existing prefix solver, rather than treating a conditional observation as
an unconditional fact.

For an actual retry with additional hypotheses, start with the step that
blocked the previous round. In a multiple-step program, check ordinary
safety goals under the strengthened hypotheses before spending effort on
their initiation and preservation. A SAT safety query even under all the
unchecked hypotheses cannot become UNSAT when any are removed. Such a step
is inconclusive, and the base can advance. A successful step still checks
every hypothesis and cut; every required step must hold before a proof.
Normal scheduling before an actual additional-hypothesis retry is unchanged.

## Alternatives examined

Preserving the first header visit alone only increases the fifo prefix
refutations from 307 to 311 and does not resolve the timeout. Reordering
safety queries alone also leaves expensive inner-transition checks.

An experiment projected an exact step counterexample onto hypothesis
visits and asked whether any remaining affine proposal could exclude it.
Some proposals can exclude that particular arbitrary state, so this test
does not eliminate the expensive retry. The projection machinery was
discarded. There is no model-projection cache in the final implementation.

The sample also exposes a remaining flat ECA cost: `a15-a25` and
`a25-a15` survive prefix screening, and strengthening the Boolean ECA
transition with them can still consume the limit. An arithmetic-class
screen was tested, but the engine already uses literal state assignments
and Boolean guards, so it does not eliminate these proposals. That
unsuccessful restriction was removed. Reducing this separate Boolean
transition cost needs a different mechanism; it is not nested-loop exit
reasoning. Observations from the temporary restriction were remeasured.

## Measurement protocol

All verifier launches use ten cores, ILP32, the unreach-call property,
incremental BMC and k-induction. Each measured run has a 60-second
`gnutimeout -s KILL` limit, including front-end compilation. At most two
verifiers run concurrently. These are local wall-clock observations on a
shared machine, not benchmark-box CPU measurements.

The combinations pool is the union of tasks whose name contains
`token_ring` or begins with `pc_sfifo`, restricted to unreach-call tasks.
The sample has 60 tasks: the four named reproductions in #1669 plus a
Python `Random(1669)` draw of 56 from the remaining sorted pool. The fixed
list and all paired observations are recorded below. The #1580 controls
are the ten minepumps identified in the #1642 survey and both pump twins.
S/F/U/T denote SUCCESSFUL/FAILED/UNKNOWN/TIMEOUT.

C counts installed proposal log entries across the run, including ordinary scalar claims. It is not a count of retained invariants or of distinct headers.

main: 11 S, 10 F, 0 U, 51 T, 0 E, change: 11 S, 21 F, 0 U, 40 T, 0 E. The 21 common answers take 9.573 → 6.753 wall seconds in total; median change/main ratio 0.967, geometric mean 0.831.

All 11 verdict changes are listed here; there are no lost or wrong answers.

| Task | Expected | Main: verdict seconds / C | Change: verdict seconds / C |
|---|---|---|---|
| `Problem05_label45+token_ring.01.cil-2` | false | T 60.004 / 165 | F 28.705 / 58 |
| `Problem05_label45+token_ring.02.cil-2` | false | T 60.004 / 271 | F 36.936 / 73 |
| `Problem05_label45+token_ring.03.cil-1` | false | T 60.004 / 440 | F 24.374 / 88 |
| `Problem05_label45+token_ring.04.cil-2` | false | T 60.004 / 485 | F 18.729 / 103 |
| `Problem05_label45+token_ring.06.cil-1` | false | T 60.004 / 280 | F 19.221 / 133 |
| `Problem05_label45+token_ring.08.cil-2` | false | T 60.004 / 163 | F 19.095 / 163 |
| `Problem05_label45+token_ring.13.cil-1` | false | T 60.004 / 238 | F 21.784 / 238 |
| `Problem05_label49+token_ring.09.cil-2` | false | T 60.004 / 178 | F 53.038 / 178 |
| `Problem05_label49+token_ring.13.cil-1` | false | T 60.003 / 238 | F 53.116 / 238 |
| `pc_sfifo_3.cil+token_ring.07.cil-2` | false | T 60.004 / 541 | F 2.345 / 236 |
| `pc_sfifo_3.cil+token_ring.10.cil-1` | false | T 60.004 / 405 | F 2.088 / 296 |

### Sixty combinations tasks

main: 0 S, 9 F, 0 U, 51 T, 0 E, change: 0 S, 20 F, 0 U, 40 T, 0 E. The 9 common answers take 6.522 → 3.765 wall seconds in total; median change/main ratio 0.687, geometric mean 0.665.

| Task | Expected | Main: verdict seconds / C | Change: verdict seconds / C |
|---|---|---|---|
| `Problem05_label40+token_ring.01.cil-1` | false | T 60.006 / 165 | T 60.004 / 58 |
| `Problem05_label40+token_ring.07.cil-1` | false | T 60.004 / 344 | T 60.003 / 148 |
| `Problem05_label40+token_ring.12.cil-2` | false | T 60.004 / 223 | T 60.004 / 223 |
| `Problem05_label41+token_ring.02.cil-1` | false | T 60.005 / 271 | T 60.004 / 73 |
| `Problem05_label41+token_ring.07.cil-1` | false | T 60.005 / 344 | T 60.003 / 148 |
| `Problem05_label42+token_ring.01.cil-2` | false | T 60.005 / 165 | T 60.003 / 58 |
| `Problem05_label42+token_ring.02.cil-1` | true | T 60.005 / 271 | T 60.005 / 73 |
| `Problem05_label42+token_ring.04.cil-1` | true | T 60.004 / 485 | T 60.004 / 103 |
| `Problem05_label42+token_ring.04.cil-2` | false | T 60.005 / 485 | T 60.004 / 103 |
| `Problem05_label42+token_ring.05.cil-1` | true | T 60.004 / 223 | T 60.004 / 118 |
| `Problem05_label42+token_ring.05.cil-2` | false | T 60.004 / 223 | T 60.008 / 118 |
| `Problem05_label42+token_ring.06.cil-1` | false | T 60.007 / 280 | T 60.004 / 133 |
| `Problem05_label42+token_ring.07.cil-2` | false | T 60.004 / 344 | T 60.004 / 148 |
| `Problem05_label42+token_ring.08.cil-2` | false | T 60.004 / 163 | T 60.004 / 163 |
| `Problem05_label42+token_ring.09.cil-1` | true | T 60.005 / 178 | T 60.004 / 178 |
| `Problem05_label42+token_ring.12.cil-1` | false | T 60.004 / 223 | T 60.004 / 223 |
| `Problem05_label43+token_ring.06.cil-2` | true | T 60.004 / 280 | T 60.005 / 133 |
| `Problem05_label43+token_ring.08.cil-1` | true | T 60.005 / 163 | T 60.005 / 163 |
| `Problem05_label44+token_ring.04.cil-1` | false | T 60.004 / 485 | T 60.004 / 103 |
| `Problem05_label44+token_ring.07.cil-1` | false | T 60.004 / 344 | T 60.004 / 148 |
| `Problem05_label44+token_ring.11.cil-2` | false | T 60.005 / 208 | T 60.009 / 208 |
| `Problem05_label45+token_ring.01.cil-2` | false | T 60.004 / 165 | F 28.705 / 58 |
| `Problem05_label45+token_ring.02.cil-2` | false | T 60.004 / 271 | F 36.936 / 73 |
| `Problem05_label45+token_ring.03.cil-1` | false | T 60.004 / 440 | F 24.374 / 88 |
| `Problem05_label45+token_ring.04.cil-2` | false | T 60.004 / 485 | F 18.729 / 103 |
| `Problem05_label45+token_ring.05.cil-1` | true | T 60.004 / 223 | T 60.003 / 118 |
| `Problem05_label45+token_ring.06.cil-1` | false | T 60.004 / 280 | F 19.221 / 133 |
| `Problem05_label45+token_ring.08.cil-2` | false | T 60.004 / 163 | F 19.095 / 163 |
| `Problem05_label45+token_ring.10.cil-2` | true | T 60.004 / 193 | T 60.004 / 193 |
| `Problem05_label45+token_ring.12.cil-2` | true | T 60.003 / 223 | T 60.004 / 223 |
| `Problem05_label45+token_ring.13.cil-1` | false | T 60.004 / 238 | F 21.784 / 238 |
| `Problem05_label46+token_ring.04.cil-2` | false | T 60.004 / 485 | T 60.004 / 103 |
| `Problem05_label46+token_ring.09.cil-2` | false | T 60.003 / 178 | T 60.004 / 178 |
| `Problem05_label48+token_ring.02.cil-1` | false | T 60.004 / 271 | T 60.004 / 73 |
| `Problem05_label48+token_ring.12.cil-2` | false | T 60.004 / 223 | T 60.003 / 223 |
| `Problem05_label49+token_ring.01.cil-1` | true | T 60.003 / 165 | T 60.004 / 58 |
| `Problem05_label49+token_ring.09.cil-1` | true | T 60.003 / 178 | T 60.004 / 178 |
| `Problem05_label49+token_ring.09.cil-2` | false | T 60.004 / 178 | F 53.038 / 178 |
| `Problem05_label49+token_ring.13.cil-1` | false | T 60.003 / 238 | F 53.116 / 238 |
| `pc_sfifo_1.cil-1+token_ring.04.cil-1` | false | F 0.191 / 224 | F 0.171 / 224 |
| `pc_sfifo_1.cil-1+token_ring.05.cil-1` | false | F 0.183 / 254 | F 0.177 / 254 |
| `pc_sfifo_1.cil-1+token_ring.13.cil-2` | false | F 0.215 / 494 | F 0.208 / 494 |
| `pc_sfifo_1.cil-2+token_ring.01.cil-1` | true | T 60.003 / 465 | T 60.004 / 134 |
| `pc_sfifo_1.cil-2+token_ring.02.cil-1` | true | T 60.004 / 586 | T 60.004 / 164 |
| `pc_sfifo_1.cil-2+token_ring.07.cil-2` | false | F 1.050 / 734 | F 0.519 / 314 |
| `pc_sfifo_1.cil-2+token_ring.08.cil-1` | true | T 60.004 / 568 | T 60.004 / 344 |
| `pc_sfifo_1.cil-2+token_ring.09.cil-2` | false | F 0.950 / 598 | F 0.602 / 374 |
| `pc_sfifo_1.cil-2+token_ring.12.cil-1` | false | F 1.324 / 688 | F 0.909 / 464 |
| `pc_sfifo_1.cil-2+token_ring.12.cil-2` | true | T 60.004 / 688 | T 60.004 / 464 |
| `pc_sfifo_2.cil-1+token_ring.05.cil-1` | true | T 60.004 / 483 | T 60.004 / 266 |
| `pc_sfifo_2.cil-1+token_ring.05.cil-2` | false | F 1.066 / 483 | F 0.476 / 266 |
| `pc_sfifo_2.cil-1+token_ring.06.cil-1` | false | F 1.297 / 555 | F 0.502 / 296 |
| `pc_sfifo_2.cil-1+token_ring.06.cil-2` | true | T 60.004 / 555 | T 60.003 / 296 |
| `pc_sfifo_2.cil-2+token_ring.09.cil-1` | false | F 0.246 / 386 | F 0.201 / 386 |
| `pc_sfifo_3.cil+token_ring.03.cil-2` | true | T 60.003 / 617 | T 60.003 / 156 |
| `pc_sfifo_3.cil+token_ring.07.cil-2` | false | T 60.004 / 541 | F 2.345 / 236 |
| `pc_sfifo_3.cil+token_ring.09.cil-1` | true | T 60.004 / 385 | T 60.004 / 276 |
| `pc_sfifo_3.cil+token_ring.10.cil-1` | false | T 60.004 / 405 | F 2.088 / 296 |
| `pc_sfifo_3.cil+token_ring.12.cil-2` | true | T 60.004 / 445 | T 60.004 / 336 |
| `pc_sfifo_3.cil+token_ring.13.cil-2` | true | T 60.004 / 465 | T 60.005 / 356 |

### Ten minepumps and both reductions

main: 10 S, 0 F, 0 U, 0 T, 0 E, change: 10 S, 0 F, 0 U, 0 T, 0 E. The 10 common answers take 2.657 → 2.583 wall seconds in total; median change/main ratio 0.986, geometric mean 0.973.

main: 1 S, 1 F, 0 U, 0 T, 0 E, change: 1 S, 1 F, 0 U, 0 T, 0 E. The 2 common answers take 0.394 → 0.405 wall seconds in total; median change/main ratio 1.029, geometric mean 1.028.

| Task | Expected | Main: verdict seconds / C | Change: verdict seconds / C |
|---|---|---|---|
| `minepump_spec1_product57.cil` | true | S 0.224 / 8 | S 0.221 / 8 |
| `minepump_spec1_product58.cil` | true | S 0.229 / 8 | S 0.226 / 8 |
| `minepump_spec1_product59.cil` | true | S 0.268 / 10 | S 0.249 / 10 |
| `minepump_spec1_product60.cil` | true | S 0.248 / 10 | S 0.262 / 10 |
| `minepump_spec2_product49.cil` | true | S 0.243 / 11 | S 0.240 / 11 |
| `minepump_spec2_product50.cil` | true | S 0.296 / 11 | S 0.254 / 11 |
| `minepump_spec2_product51.cil` | true | S 0.304 / 14 | S 0.308 / 14 |
| `minepump_spec2_product52.cil` | true | S 0.287 / 14 | S 0.280 / 14 |
| `minepump_spec2_product57.cil` | true | S 0.278 / 16 | S 0.267 / 16 |
| `minepump_spec2_product58.cil` | true | S 0.280 / 16 | S 0.276 / 16 |
| `kinduction_pump_relation_safe` | true | S 0.193 / 5 | S 0.205 / 5 |
| `kinduction_pump_relation_false` | false | F 0.201 / 5 | F 0.200 / 5 |

## Validation

Producer units cover nesting in one function, nesting across an acyclic
intermediate callee, exclusion of descendant headers, and retention of an
independent flat loop. Existing units still cover the original eight-cell
boundary, escaping globals and mixed phi/global operands. Walker units
check that the first arrival survives resumed bounds, that its guarded
initiation failure remains SAT when the latest arrival satisfies the claim,
and that observation storage stops when consumed.

Both pump reductions were also compiled natively with clang's address and
undefined-behavior sanitizers. Exhaustive six-round Boolean inputs cover
4096 sequences per twin: safe reaches no error, false reaches the error in
1644 sequences, with no sanitizer diagnostics. Leak detection is disabled;
address and undefined-behavior checks remain enabled. This finite oracle
supports the regression tests; it is not the safety proof.

The first scheduling experiment changed two settled-step diagnostic counts
without changing verdicts. Retry ordering was narrowed to rounds that actually
install additional hypotheses; both checks then passed without changing C tests.

| Check | Result | Wall seconds |
|---|---|---:|
| Final targeted producer, walker and pump checks | 4 passed, zero failures | 3.31 |
| First alternating ctest partition | 2615 entries, 5 expected skips, zero failures | 180.79 |
| Second alternating ctest partition | 2615 entries, 5 expected skips, zero failures | 217.59 |

Both full partitions ran on the final implementation. Temporary timing and
arithmetic-screen experiments were removed; source restoration was checked
byte for byte. The measured final binary is a copy of the final build,
with matching library models. Earlier observations affected by the temporary
arithmetic screen were remeasured before producing this table.


Follow-up issues: #1679 (flat Boolean ECA retries, nested-loop exit relations,
the broader cell families of the #1642 survey).
