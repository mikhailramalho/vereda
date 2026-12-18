# Batched, demand-driven unsigned entry bounds

Part of #2010. This change addresses the slowdown introduced by #2109.

A loop invocation snapshots each initialized integer global in its write set.
The unsigned lower bound holds initially by equality. Previously every such
bound was assumed and checked immediately, even if the safety proof did not
need it. Floating-point tasks repeatedly paid for exact step solves when each
solve rejected just one decreasing global.

The walker now records a guarded probe for each eligible, unproposed bound.
A safety counterexample that reaches a probe motivates proposing that global,
including in nested transitions. This changes proof search only: every assumed
bound still has the original per-invocation snapshot and preservation checks.
All three entryBounds call sites retain their back-edge obligations, including
inner transitions and transitions through earlier callees. Rejected header/global
pairs are never proposed again. No counterexample to a step is reported as a
reachable program failure; the base still establishes failures.

The final step model is inspected while its solver scope remains open. Every
entry obligation true in that model can be rejected together with the selected
obligation. Unknown model values do not reject bounds. NaN refinement and exact
arithmetic retries clear the collected proposals and rejections before observing
the replacement model. A selected failed entry obligation is rejected even when
model evaluation is unavailable. Dropping several refuted hypotheses weakens the
next step and cannot authorize a proof. A successful step must discharge every
remaining obligation.

Checkpoint creation saves the probe-vector length; restore truncates it alongside
checks and removes restored-away entry-check indices. The saved probe terms refer
to the same persistent encoder state as the saved check terms. An entry-bounds
walk requires both output collections, avoiding a null probe sink.

The new batch and unused-bound tests have safe/false twins with explicit verdicts
at both target widths. A separate bound-one batch diagnostic requires two different
globals to be dropped consecutively, before the base can reach the actual error.
The false twins reach their errors at bound three. Native executions use a finite
deterministic implementation of the nondeterministic input to exercise two loop
iterations; these are concrete witnesses, not exhaustive native proofs.

## Validation and measurements

Across the 64 task/mode combinations, main proves 46 and times out on 18;
the batch build proves 61 and times out on three. No baseline TRUE becomes
UNKNOWN, FALSE, ERROR or TIMEOUT. Szymanski proves TRUE at bound one in both
modes with both binaries. Every direct entry regression retains its expected
verdict; the batch-drop log expectation deliberately distinguishes the builds.

All 2,195 matching regression tests pass. The sample has 22 Hardness tasks, five
ECA and five Sequentialized tasks with unreach-call labelled true, including
Hardness 18 and 100, each run for 60 s with main and with this change, in
sequential and parallel k-induction. Times include compilation and are guides.
Native 64-bit runs of the safe twins exit normally and the false twins reach
their error; the 32-bit runs could not be executed here.

Szymanski uses #2109's survey adaptation: an unused void pointer
argument on each worker, preserving the body, and max-k-step one.
Regression exit zero means all RUN expectations matched. The batch-drop expectation
requires consecutive drops of distinct globals. Its UNKNOWN is intentional at
bound one; the false twin must fail at three. Other new twins require SUCCESSFUL
or FAILED at both widths. The unused safe twin additionally forbids entry drops.

| Task | Main sequential | Batch sequential | Main parallel | Batch parallel |
| --- | --- | --- | --- | --- |
| hardness/hardness_codemodifications_dependencies_file-18.c | TIMEOUT 60.014s | TRUE 18.492s | TIMEOUT 60.012s | TRUE 15.987s |
| hardness/hardness_codemodifications_dependencies_file-100.c | TIMEOUT 60.017s | TRUE 17.551s | TIMEOUT 60.021s | TRUE 20.016s |
| hardness/hardness_codemodifications_dependencies_file-0.i | TRUE 7.345s | TRUE 1.385s | TRUE 7.807s | TRUE 1.178s |
| hardness/hardness_codemodifications_dependencies_file-1.i | TRUE 4.732s | TRUE 0.444s | TRUE 4.577s | TRUE 0.546s |
| hardness/hardness_codemodifications_dependencies_file-10.i | TRUE 0.938s | TRUE 0.505s | TRUE 0.691s | TRUE 0.510s |
| hardness/hardness_codemodifications_dependencies_file-101.i | TIMEOUT 60.010s | TRUE 2.116s | TIMEOUT 60.014s | TRUE 1.425s |
| hardness/hardness_codemodifications_dependencies_file-102.i | TIMEOUT 60.020s | TRUE 1.922s | TIMEOUT 60.016s | TRUE 2.512s |
| hardness/hardness_codemodifications_dependencies_file-103.i | TIMEOUT 60.017s | TRUE 0.934s | TIMEOUT 60.029s | TRUE 1.346s |
| hardness/hardness_codemodifications_dependencies_file-104.i | TRUE 55.670s | TRUE 2.074s | TRUE 54.230s | TRUE 1.763s |
| hardness/hardness_codemodifications_dependencies_file-105.i | TIMEOUT 60.018s | TRUE 7.921s | TIMEOUT 60.026s | TRUE 7.485s |
| hardness/hardness_codemodifications_dependencies_file-106.i | TRUE 57.906s | TRUE 1.726s | TRUE 56.727s | TRUE 1.162s |
| hardness/hardness_codemodifications_dependencies_file-107.i | TIMEOUT 60.011s | TRUE 4.157s | TIMEOUT 60.012s | TRUE 4.347s |
| hardness/hardness_codemodifications_dependencies_file-108.i | TRUE 15.668s | TRUE 1.982s | TRUE 15.738s | TRUE 1.508s |
| hardness/hardness_codemodifications_dependencies_file-109.i | TRUE 5.537s | TRUE 0.509s | TRUE 5.565s | TRUE 0.705s |
| hardness/hardness_codemodifications_dependencies_file-11.i | TRUE 4.032s | TRUE 0.334s | TRUE 4.421s | TRUE 0.706s |
| hardness/hardness_codemodifications_dependencies_file-110.i | TRUE 6.872s | TRUE 0.634s | TRUE 6.799s | TRUE 0.439s |
| hardness/hardness_codemodifications_dependencies_file-111.i | TRUE 3.230s | TRUE 0.370s | TRUE 3.189s | TRUE 0.587s |
| hardness/hardness_codemodifications_dependencies_file-112.i | TRUE 20.908s | TRUE 0.821s | TRUE 20.815s | TRUE 0.770s |
| hardness/hardness_codemodifications_dependencies_file-113.i | TRUE 39.378s | TRUE 1.263s | TRUE 40.714s | TRUE 0.812s |
| hardness/hardness_codemodifications_dependencies_file-114.i | TRUE 4.712s | TRUE 0.469s | TRUE 5.032s | TRUE 0.552s |
| hardness/hardness_codemodifications_dependencies_file-115.i | TRUE 3.555s | TRUE 0.290s | TRUE 3.492s | TRUE 0.518s |
| hardness/hardness_codemodifications_dependencies_file-116.i | TRUE 8.978s | TRUE 0.735s | TRUE 9.122s | TRUE 0.694s |
| eca-rers2012/Problem01_label00.c | TRUE 17.770s | TRUE 2.017s | TRUE 18.904s | TRUE 1.397s |
| eca-rers2012/Problem01_label01.c | TRUE 18.203s | TRUE 2.157s | TRUE 18.292s | TRUE 1.717s |
| eca-rers2012/Problem01_label02.c | TRUE 18.451s | TRUE 1.917s | TRUE 18.003s | TRUE 2.060s |
| eca-rers2012/Problem01_label03.c | TRUE 18.842s | TRUE 1.519s | TRUE 17.849s | TRUE 1.299s |
| eca-rers2012/Problem01_label04.c | TRUE 18.361s | TRUE 1.237s | TRUE 18.959s | TRUE 2.089s |
| seq-pthread/cs_dekker.i | TRUE 2.919s | TRUE 1.338s | TRUE 3.033s | TRUE 0.684s |
| seq-pthread/cs_dekker_unfair.i | TRUE 3.031s | TRUE 0.697s | TRUE 2.759s | TRUE 0.806s |
| seq-pthread/cs_fib-1.i | TIMEOUT 60.009s | TIMEOUT 60.004s | TIMEOUT 60.018s | TRUE 58.885s |
| seq-pthread/cs_fib_longer-1.i | TIMEOUT 60.009s | TIMEOUT 60.004s | TIMEOUT 60.012s | TIMEOUT 60.006s |
| seq-pthread/cs_lamport.i | TRUE 2.493s | TRUE 1.042s | TRUE 2.441s | TRUE 1.274s |

| Regression | Binary | Result | Seconds |
| --- | --- | --- | ---: |
| batch  | main | SUCCESSFUL / SUCCESSFUL (expectations exit 0) | 0.768 |
| batch  | batch | SUCCESSFUL / SUCCESSFUL (expectations exit 0) | 0.765 |
| batch_false  | main | FAILED / FAILED (expectations exit 0) | 0.768 |
| batch_false  | batch | FAILED / FAILED (expectations exit 0) | 0.764 |
| unused  | main | SUCCESSFUL / SUCCESSFUL (expectations exit 0) | 0.661 |
| unused  | batch | SUCCESSFUL / SUCCESSFUL (expectations exit 0) | 0.664 |
| unused_false  | main | FAILED / FAILED (expectations exit 0) | 0.777 |
| unused_false  | batch | FAILED / FAILED (expectations exit 0) | 0.781 |
| batch_drop  | main | UNKNOWN / UNKNOWN (expectations exit 1) | 0.847 |
| batch_drop  | batch | UNKNOWN / UNKNOWN (expectations exit 0) | 0.859 |
| safe  | main | SUCCESSFUL / SUCCESSFUL (expectations exit 0) | 0.920 |
| safe  | batch | SUCCESSFUL / SUCCESSFUL (expectations exit 0) | 1.018 |
| decrease  | main | UNKNOWN (expectations exit 0) | 0.410 |
| decrease  | batch | UNKNOWN (expectations exit 0) | 0.420 |
| decrease_deep  | main | FAILED (expectations exit 0) | 0.417 |
| decrease_deep  | batch | FAILED (expectations exit 0) | 0.417 |
| reset  | main | UNKNOWN (expectations exit 0) | 0.363 |
| reset  | batch | UNKNOWN (expectations exit 0) | 0.366 |
| szymanski --k-induction | main | TRUE (expectations exit 0) | 32.013 |
| szymanski --k-induction-parallel | main | TRUE (expectations exit 0) | 27.702 |
| szymanski --k-induction | batch | TRUE (expectations exit 0) | 42.238 |
| szymanski --k-induction-parallel | batch | TRUE (expectations exit 0) | 34.011 |

Follow-up issues: none
