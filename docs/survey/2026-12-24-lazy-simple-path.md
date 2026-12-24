# Refine repeated states in induction models

An error reachable by a shortest execution has no repeated complete
header state on its path. Splice out such a cycle and replay the same
suffix choices to obtain a shorter execution. This applies only to
the induction property. Candidate entry and preservation, unwinding,
and base checks still cover executions of every length.

## Obligation and scope

Keep the existing opt-in --simple-path audit, including callees,
writes visible after loop exit, live PHIs, and the complete footprint.
The walk stores its existing persistent history before the checked
iteration. On resume, the frame and property checks roll back to that
checkpoint. The first visit after rollback replaces the model reader's
view of the history. An incomplete footprint supplies no comparisons.

On a failing step model partition visits by one component at a time.
Stop inspecting a visit once it is unique. Skip a visit if the model
has no value for a required field. Within each remaining group add
disequalities for consecutive reached visits in that group, including
both reachability guards. Each symbolic exclusion compares the full
snapshots. The model values only direct which pairs to compare.
Repeat the solver decision when a property was refined. A new model
may repeat a different pair. The number of possible pairs is finite,
but in the worst case there can still be quadratic work and many solves.

## Hardware comparison

From nightly 51510907550 use hardware-verification-bv inputs named
btor2c-lazyMod.<task>.c at SV-Benchmarks eb5dbd4c217. Compare Release
LLVM 23.1.6 builds of 6273a6e95 and this change. Run vereda-wrapper.py
with --incremental-bmc --k-induction, unreach-call.prp and individual
witness files. Eager means main with --simple-path. Lazy uses the
on-demand implementation, originally in place of --simple-path and
now available separately as --lazy-simple-path. Default leaves both
options off. Limits apply
only to measurement, including compilation. The host was shared.

At 60 seconds with eight workers all four safe LP64 tasks timed out
by default. The last bounds started were 807 for diagonal, 321 for
client_server, 61 for Heap and 141 for h_Vending. Both eager and lazy
proved all four on ILP32 and LP64. Both found the three errors on
both widths, at the same bounds as default LP64.

A second run paired LP64 measurements with six workers and 90 seconds
per task. Times are wall seconds. Memory is the last reported peak in MB.

| Task | Verdict | Bound | Eager s | Lazy s | Eager MB | Lazy MB |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| diagonal | TRUE | 33 | 2.08 | 1.88 | 61 | 51 |
| client_server | TRUE | 11 | 1.62 | 1.22 | 55 | 54 |
| Heap | TRUE | 31 | 42.11 | 42.71 | 197 | 168 |
| h_Vending | TRUE | 23 | 18.16 | 22.11 | 110 | 109 |
| anderson.3.prop1-back-serstep | FALSE | 5 | 1.17 | 1.32 | 67 | 67 |
| collision.2.prop1-back-serstep | FALSE | 7 | 8.09 | 6.34 | 158 | 158 |
| arbitrated_top_n5_w8_d16_e0 | FALSE | 19 | 24.22 | 23.40 | 180 | 180 |

Two slow controls timed out in all three modes. Default reached deeper
bounds on both, so keep the option off by default. Lazy reduced peak
memory compared with eager even at equal or greater depth.

| Task | Default k | Eager k | Lazy k | Default MB | Eager MB | Lazy MB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| cal179 | 185 | 43 | 43 | 300 | 424 | 166 |
| vis_arrays_am2910_p2 | 341 | 129 | 161 | 186 | 334 | 157 |

The h_Vending slowdown repeated. Three additional paired runs took
12.18, 7.44 and 7.33 s eager and 13.48, 10.29 and 8.69 s lazy.
A run with VEREDA_TRACE_QUERIES=1 recorded 45 step solver queries eager
and 104 lazy. Delaying comparisons can require repeated SAT calls.

A second prototype blocked every pair in each group of equal reached
visits, including nonconsecutive pairs. In three runs side by side with
query tracing, median time on h_Vending was 7.18 s eager, 8.84 s lazy
and 10.74 s with all pairs. Step queries numbered 45, 104 and 105.
Use consecutive occurrences to keep a single refinement linear in the
number of visits, and retain the eager option for users who prefer
its solver behavior.

## Other programs

From eca-rers2012 take the first six labels of each expected verdict
for each of Problem01 to Problem03 in lexical order. Run ILP32
--property unreach-call --incremental-bmc --k-induction --max-k-step 5
with eight workers and ten seconds wall, no witness. Default and
eager each returned 13 proofs and five failures. Lazy returned 12 and
six. Retry all three differences (Problem02 labels 16 and 43 and
Problem03 label 02) with 45 seconds and three workers. Every mode
found both errors at bound three and proved the safe task at one.
This leaves 13 proofs, six errors and 17 paired timeouts per mode.

The new two-cycle regression has two distinct unreachable components.
The unchecked arbitrary start can remain in either. Default was
inconclusive through four. Eager and lazy prove the property at three.

The all-pairs prototype ran 2,369 checks matching kinduction_,
termination_lasso, incremental_resume and termination_recurrent.
There were 2,362 passes and seven existing skips. After selecting
consecutive occurrences, rerun all 82 focused simple-path, exclusion,
distinctness, coverage and related lasso checks. All passed, including
the hidden-state, oversized-footprint and reachable-error controls
under both options and at both widths.

Follow-up issues: none.
