# Keep constant-trip calls on the base-case path (#1413, round three)

Expansion made six array-crafted reachability tasks slower by enabling an unhelpful step, not by losing an array summary. Main reports one summarized loop in every task (the nondet array initializer) and proves the property by complete base-case unwinding. The reductions are not summarized: bitwise accumulation and sums of changing array loads are not evaluable SCEV header recurrences; the rotation also reads another index of its written array.

The original callee loop is loop 0, source .i line 23. Expansion copies its three calls into main. LoopInfo visits the third reduction copy first, so step 0 tries that copy (for.cond.i14 for bAnd/bor/mapsum, for.cond.i15 for mapavg). Earlier copies become transitions whose arbitrary accumulator values do not establish equality of the three results. This step is inconclusive, and each larger k rebuilds/unrolls it again. The base walks remain short while the step's bitvector/division queries consume the budget. The other step headers are not reached after that first inconclusive step.

| Task | Main final base bound | Main base walk / solve (s) | Round 2 completed step walk / solve (s) | Round 2 timeout stage |
|---|---:|---:|---:|---|
| bAnd3 | 10001 | 0.778 / 2.310 | 1.607 / 25.689 | step construction after base cut 4095 |
| bor3 | 10001 | 0.801 / 2.568 | 1.679 / 17.766 | step query k=2047 |
| mapavg2 | 1001 | 0.075 / 0.115 | 0.110 / 5.657 | step query k=127 |
| mapavg3 | 10001 | 0.845 / 1.331 | 0.462 / 19.356 | step query k=511 |
| mapsum3 | 10001 | 0.912 / 0.638 | 3.715 / 12.356 | step query k=2047 |
| mapsum4 | 100001 | 10.331 / 7.838 | 3.772 / 12.157 | step query k=2047 |

These are the initial paired 30 s profiles. Completed timers exclude the unfinished query/construction at the timeout.

The fix restricts expansion to repeated eligible functions with an outer loop whose exact backedge count is not a SCEVConstant, or an outside-loop callee needing such expansion. Exact constant-trip calls stay intact and can finish in the original base case. The test is structural, has no size threshold or time switch, and proves no property itself. Unchanged concrete BMC checks still decide safety; symbolic-entry calls retain per-copy steps. Trip counts are queried only for actual repeated expansion candidates, avoiding extra SCEV work on single-entry nonlinear programs.

`kinduction_constant_calls_safe` checks three fixed-trip reductions in both data models, requires complete base unwinding and forbids solving a step. Its native Clang ASan/UBSan run exits 0. The reach_error boundary IR test now uses a nondeterministic loop, so it still exercises the boundary guard rather than passing merely because the new constant-trip restriction excludes it.

All ten no-overflow gain inputs produce byte-identical prepared IR to round two (only temporary ModuleID lines are omitted from the hashes). The partial mod-count reachability gain is also unchanged. The max10 reachability input now matches main's IR; its old near-limit gain did not reproduce at 30 s on main, round two or the fixed build. All six losses now match main's IR exactly. This also shows that the reported geo1 near-limit loss is not an IR expansion change.

Both full ctest halves pass: `100% tests passed, 0 tests failed out of 2087` (73.22 s odd, 119.57 s even), with three existing skips total. All 19 inputs from the two sweep files were rerun at 30 s with each binary's own frontend and YAML model, with no wrong verdict or main/fixed answer regression. Five of the six losses complete in the final serial 30 s run. Mapsum4 reaches the same final base query in both and times out; an explicitly separate 60 s diagnostic completes at bound 100001 (main 31.80 s, fixed 19.05 s). Ten overflow gain IRs and the partial-mod-count gain IR are unchanged from round two; max10's old 30 s gain did not reproduce in any of the three binaries.

Follow-up issues: none.
