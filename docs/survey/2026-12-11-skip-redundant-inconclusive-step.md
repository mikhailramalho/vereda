# Keeping inconclusive inductive steps that already solved their final list (#1330)

Recorded 2026-12-11.

In #1306 (`docs/survey/2026-12-10-settled-inductive-steps.md`), the k-induction
round began skipping settled steps when a candidate list change restarted the
round from loop 0, as long as the change did not touch any header the step's
walk had evaluated. Only steps that held were settled: when step `j` was
inconclusive and changed the shared candidate list, the driver reset
`solvedDepth[j]` to `0` and restarted the round, so once steps `0 .. j-1` held
without changing any header of `j`, step `j` was solved a second time at the
same bound with the very list it had just left behind (even for a single-loop
program).

## Soundness

Inside `inductiveStep`, `abstractInner` only grows during a call. When
`inductiveStep` returns inconclusive (`false`) with `abstractInner` empty and
the driver does not strip any candidate at a retired header (`!assumedRetired`),
all of the following hold:

1. `suspended` is empty (`suspended.push_back` is guarded by
   `!abstractInner.empty()`), so `restore()` at return is a no-op and
   `candidates.list` at return is the exact list solved in the final iteration
   of `inductiveStep`.
2. `candidateInner` is empty, and none of the lazy inner-loop producers
   (`recurrenceBoundCandidates`, `comparisonCandidates`, `relationalCandidates`)
   ran; `innerBounds`, `boundHeaders`, `comparisonHeaders`, `relationalHeaders`
   and `relationalOuterHeaders` were neither read nor written.
3. The final iteration of `inductiveStep` walked and solved `candidates.list`
   with `abstractInner = {}` and `candidateInner = {}`, and recorded in
   `candidates.headers` every header at which `Walker::candidates()` evaluated
   the list (unconditionally, even when `list` had no candidates for that
   header). Neither a candidate check nor an inner unwinding cut failed in that
   solve (otherwise the loop would have dropped a candidate or pushed to
   `abstractInner` and retried).
4. Any subsequent call to `inductiveStep` at the same depth with a list that
   agrees with `candidates.list` on every header in `candidates.headers` walks
   the exact same formula, drops no candidates, abstracts no inner loop, and
   returns `false`.

When `abstractInner` is non-empty, settling an inconclusive step is unsound for
two independent reasons:

- `restore()` may put suspended candidates back into `candidates.list` after
  the final solve, so the returned list was never solved.
- Even when `suspended` is empty, `relationalCandidates` may have added an
  outer-header candidate to `candidates.list` while an inner loop was replaced
  by its over-approximating transition. Retrying from `abstractInner = {}` with
  that outer candidate already present can make the inner loop's cut
  unreachable and prove the step at the same bound
  (`tests/vereda/kinduction_inconclusive_abstract_inner_rerun.c` exercises this
  directly: bound 1 is inconclusive with both inner loops abstracted, then
  proves safety when retried from `abstractInner = {}`).

## The change

`inductiveStep` now reports via `bool *abstracted` whether `abstractInner` was
non-empty during the call (recorded on every exit path). The driver tracks
`stepSettled[j] = !assumedRetired && (*holds || !abstracted)`. When a candidate
list change restarts the round, only unsettled steps (and steps whose evaluated
`headers` intersect the changed headers) have `solvedDepth` cleared. Loop
retirement and `additionalRecurrences` still clear `solvedDepth` and
`stepSettled` for all steps.

## Numbers

`--k-induction --max-k-step 2 --property unreach-call`, pinned to CPUs 0-9.
`gen4` is #1306's two-loop probe (loop in `main`, second loop in a callee, `F`
wrong `[0,4)` candidates per loop, all counters incremented together; `#1239`
and `#1305` have since landed, reducing `gen4` at `F = 32` from 23 s to 37 ms).
`gen4_indep` increments each counter under its own nondet branch so candidates
drop one by one. `gen4_heavy` adds a nonlinear reachability condition in the
inconclusive callee loop. All runs answer UNKNOWN at bound 2 in both builds.

| probe | F | solves before → after | walks before → after | step solve s before → after | total s before → after |
|---|---|---|---|---|---|
| gen4 | 8 | 9 → 8 | 9 → 8 | 0.004 → 0.004 | 0.024 → 0.024 |
| gen4 | 16 | 9 → 8 | 9 → 8 | 0.004 → 0.004 | 0.029 → 0.028 |
| gen4 | 32 | 9 → 8 | 9 → 8 | 0.008 → 0.007 | 0.037 → 0.037 |
| gen4 | 64 | 9 → 8 | 9 → 8 | 0.010 → 0.010 | 0.064 → 0.063 |
| gen4_indep | 16 | 37 → 36 | 37 → 36 | 0.066 → 0.067 | 0.207 → 0.214 |
| gen4_heavy | 32 | 7 → 6 | 7 → 6 | 0.025 → 0.018 | 0.058 → 0.050 |

Every probe drops the redundant `Resuming inductive step at bound 1` solve
(1 → 0) on the inconclusive callee step.

## Tests

- `tests/vereda/kinduction_settled_inconclusive_step.c` (-m32 and -m64):
  `main`'s loop holds and `count`'s loop drops a wrong `[0,4)` candidate while
  remaining inconclusive without inner abstraction; asserts no redundant bound-1
  resume and at most 3 step solves.
- `tests/vereda/kinduction_inconclusive_abstract_inner_rerun.c` (-m32 and -m64):
  an outer loop whose first bound-1 step abstracts two inner loops, proposes
  relational outer candidates, and ends inconclusive (also restoring a
  suspended candidate); asserts the step is retried at bound 1 and proves
  safety.
- `tests/vereda/kinduction_settled_inconclusive_earlier_affected.c` (-m32 and
  -m64): two sequential loops in `main` where step 0 initially holds using
  step 1's wrong candidate; when step 1 drops it and stays inconclusive, step 0
  is unsettled and re-solved while step 1 is not solved again.

Follow-up issues: #1331 (keep a settled step's solver across a list change)
remains open.
