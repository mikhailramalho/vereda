# Exact loop counts in incremental base walks (#1384)

## Reconstructing the comparison

I joined the unreach-call XML rows by YAML basename from Vereda run
48519044651 (status TIMEOUT) and ESBMC run 48052252562 (category correct)
for ReachSafety-Combinations and ReachSafety-ProductLines. That gives the
original 65 tasks. The 32 ProductLines entries are eight minepump spec3
and 24 spec5 cases. The spec1 and spec2 sample in the
[earlier survey](2026-12-12-combinations-productlines.md) covers different
products.

On main at 6be618ec8 the 32 pumps already prove at bound one and all
eight square plus soft-float tasks already report the float violation.
All 25 remaining tasks have the same obstruction. They combine
pals_lcr.N.1.ufo.BOUNDED-2N.pals with Problem12 labels 01, 02, 04, 05
and 09 for N from four through eight. Steps one and three are inconclusive.
At seven the base solver is still running when the timeout expires.
The counterexample needs the last of 8 to 16 rounds in the first branch.
Increasing the global bound also expands the second branch. For example,
ESBMC's N=5 label02 log cuts main2 at iteration one and reports
assert.assertion.1 in the first base case. The
[local-depth controls](2026-12-12-combinations-last-round.md) confirm
that finishing the finite loop alone suffices on all 25 inputs.

## Scheduling

Use the walker's existing small exact SCEV count limit (64 backedges)
and the existing shared folding budget. At a cut with header index i,
the remaining header visits through the final test cost count - i + 1.
Require the entire remainder to fit, then charge each extra visit as it
happens. Recheck after nested loops and calls because they share the same
budget. The separate next-bound window keeps its previous precedence.
A symbolic maximum alone cannot unlock the new permission.

An exact count is only a scheduling hint. Each round executes with its
actual guard, checks and memory effects. A cut still carries its unwinding
obligation and checkpoint. The base can collect more reachable candidate
visits, without extending induction hypotheses. Explicit local limits
and nonincremental walks are unchanged. A costly callee can still make
one extra round expensive. The allowance counts rounds, not instructions.

## Paired measurements

SV-Benchmarks eb5dbd4c217, LLVM 23.1.6, ILP32, unreach-call.prp,
--incremental-bmc --k-induction, eight workers on CPUs 0 through 9,
60 seconds wall time per task including compilation. Timings are single
observations under varying concurrent load. A baseline invocation that
overlapped relinking was discarded and repeated with the saved main
binary, as were the eight square controls.

| Group | Main verdict and wall seconds | Changed verdict and wall seconds |
|---|---|---|
| 32 minepump | TRUE 0.265–0.420 | TRUE 0.365–0.522 |
| 8 square | FALSE_REACH 2.338–3.040 | FALSE_REACH 0.466–0.567 |
| 25 pals | TIMEOUT 60 | FALSE_REACH 5.229–8.087 |

Across the 25 pals cases, main spent 5.578 s preparing IR and 540.761 s
walking the base. Completed base queries took 3.556 s, excluding the
25 unfinished k=7 solves. Steps took 2.760 s walking and 1.183 s solving.
With the change, IR preparation took 4.747 s, base walks 1.635 s and base
solves 0.531 s. Every case failed at k=1 before induction. The final i2
in each trace was 2N-1. I checked the trace values and verdicts without
independent witness replay. All 40 controls still finish at k=1.

The guarded finite unit exercises 32- and 64-bit loops with symbolic
aborting paths, a candidate-collecting base, nested work, a hard local
bound and resume. The location regression retains both cuts with a
symbolic exit in its first loop. The exact four-round regression now
expects completion on the first walk.

Follow-up issues: #1906 (expensive rounds and independent progress).
