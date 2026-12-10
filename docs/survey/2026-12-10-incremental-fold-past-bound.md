# Incremental BMC: loops whose exit tests fold run past the bound (#1325)

Under incremental BMC a loop whose trip count is a constant once the walk
reaches it, but which SCEV cannot bound, made Vereda raise the bound to that
count. The library models' loops over string literals are the common case:
strlen over a 64-character literal needed 65 bounds, snprintf with a
64-character format and a `%5d` 66, wcschr and wcsrchr in `model_wmem.c` 4.
Every one of those bounds walked the program again and asked the solver about
a cut that every path reached.

## The change

In `loop()`, an iteration past the bound is still walked, not cut, when it is
reached on the guard the loop was entered on and the iteration before it made
no claim whose violation did not fold to false. The first condition means
every exit test on the way folded, so the walk is exact and the cut can never
be avoided by a larger bound. The second means the solver has nothing to find
in those iterations, so walking on loses no early counterexample: a loop with
a check, or with an inner loop cut at the bound, keeps the usual schedule and
a bug in its third iteration is still found at bound 4. All loops of a walk
share one budget of `maxBoundedUnroll` iterations past the bound (383 by
default, 1,024 with a property file), so a loop that folds forever, such as
`while (!g);`, is still cut and gives UNKNOWN as before. A first version
capped each loop alone; an independent review found that nested folded loops
then multiply, and `if (nondet) reach_error();` before four nested loops of 64
ran out of memory where main answers FAILED in 0.13 s. A bound given with
`--unwindset` stays a hard cap (pragmas are off under incremental BMC).
Without incremental BMC nothing changes.

The entry guard and the open-claim count live in the frame, keyed by loop,
because `loop()` starts again at each iteration whose body suspends for a
call. A first version kept the entry guard in a local, which reset at every
call, and let wcsrchr's loop run to the largest bound.

## Numbers

Bounds checked and wall time (main's binary vs this change, three pinned cores):

| probe | 16 | 64 | 256 |
|---|---|---|---|
| snprintf literal + `%5d` | 18 → 1 | 66 → 1 | 258 → 1 |
| strlen of a literal | 17 → 1 | 65 → 1 | 257 → 1 |
| two counting loops over `int n = N` | 6 → 1 | 8 → 1 | 10 → 1 |
| factoring 65521 + strlen | 17 → 1 (0.21 → 0.18 s) | 65 → 1 (0.26 → 0.19 s) | 257 → 1 (0.46 → 0.19 s) |

Verdicts are unchanged. Over the Vereda suite (3,651 runs) no verdict changed.
The bounds checked dropped from 10,061 to 9,247 and the summed wall time from
1,832 s to 1,196 s. 228 runs need fewer bounds and 3 need more.

The 3 that need more are `incremental_resume_recursive_prefix`. Its third run
went from 81 bounds to 201. There, `sum` recurses 200 deep and runs a
128-iteration loop in each frame. On main that loop was the cut that decided
the bound, and with its SCEV trip count known the bound doubled (1, 2, 4, ...,
128). The recursion then needed 129 to 201 one by one. Now the loop folds at
bound 1 and only the recursion is cut. The recursion bound has no known depth,
so it rises one step at a time from 1 to 201. Wall time went from 0.16 s to
0.24 s.

## Tests

New: `incremental_folded_loop` (strlen of a 200-character literal reaches
the error at bound 1), `incremental_folded_forever` (a loop that folds
forever still ends UNKNOWN at `--max-k-step`) and
`incremental_folded_loop_call` (a loop calling a function, with a nondet
exit, is still cut at each bound).

37 tests used loops of constant trip count to make incremental BMC need
several bounds: to resume, retire checkpoints, defer unwinding-only solves,
dump one formula per bound, or reach the k-induction inner-cut paths. Those
loops now finish at bound 1. 31 of them now take their trip count from a
nondet `n`: `i < K && i < n`, with `__VERIFIER_assume(n >= K)` after the
loop. The exit test then depends on the path, the trip count stays K, and the
`i < K` half keeps the SCEV bound that bound skipping and deferral need.
`assume(n == K)` does not work: the walker substitutes K for `n`, on main
too. Neither does `assume(n <= K)` alone, which drops the SCEV bound and
makes `s += i` loops summarisable. The walk sequence of each rewrite
(bounds, resumes, summaries) matches main's on the original test. The one
difference is that the last "Bound k too small" before a loop is fully
unwound often becomes "Deferring unwinding-only solve until bound k+1", since
the unwinding claim no longer folds to true.

`incremental_defer_unwind_limit` gives its first loop no SCEV bound
(`assume(n <= 2)` before, `n == 2` after), so that the deferral it checks is
not taken for that loop. Five tests keep their constant loop and add a check
the walker cannot fold, `__VERIFIER_assert(u * u != 2)`, to keep the loop cut:

- `incremental_bmc`, `incremental_bmc_locations` and
  `incremental_bmc_location_fallback` check the "Bound k too small" line, which a nondet exit turns into a deferral or, without
  `--no-summarize-array-loops`, a summary.
- `kinduction_nested_relational_reset_false`'s loops already run on a nondet
  `n`. Its inner loop's first exit test is the outer loop's, so the first
  iteration folds.
- `cex_heap_pointer_resume` needs its callee's loop cut. With a nondet exit
  there, the counterexample loses the `copy = holder;` steps after the loop,
  on main too.

Follow-up issues: the recursion bound rises one step at a time when no loop
decides the bound (incremental_resume_recursive_prefix, 81 → 201 bounds);
after an incremental resume, the counterexample drops the assignments after
a callee loop whose exit depends on a nondet value (`copy = holder;` in
cex_heap_pointer_resume, on main too). Neither is filed yet.

## Removing the folds-forever cost regression (#1356)

Do not fold past the bound when every CFG edge leaving the loop is
statically untaken: each exiting block must have a conditional branch whose
condition is a constant integer (directly or by LLVM ConstantFoldInstruction),
and its selected successor must remain inside the loop. Unknown conditions,
including poison, do not establish this. Such a loop cannot complete through
an exit edge, regardless of how its memory, counters or call results change.
Extra iterations cannot make folding finish it. Keep ordinary bounded
walking, including its checks, calls, checkpoints and unwinding claims;
do not discard the path as the existing, stronger `endless()` audit does.
This rule has no work threshold and leaves genuine counting exits eligible.

Repeated full state was considered first. Display::run calls gettimeofday,
which havocs its output object and returns a fresh term on each visit.
The timeout stores and the external stream calls also change memory.
Header phis alone therefore do not form a closed state. A general comparison
would need data/provenance arrays, known bytes, separate arrays, byte
initialisation and dead/lifetime state, along with phis and allocation/object
metadata; path facts and call/return state also affect walker replay. Trace
history is an output, not a program input, and cannot simply be required to
repeat. The heavy forever probe additionally has a changing counter. No
general repeated-state machinery is needed for the rule above.

Across bounds, foldBudget already lives in the retained Incremental::Impl's
Walk and is not replenished by advance(). Its checkpoint retains the walked
prefix. A nonresumable walk is rebuilt by the driver and loses this history,
but remembering exhaustion there would not remove the first-walk regression.

Measurements use the front end, CPUs 70–79, 120 s timeout and 4 GiB address
space. Memory below is peak RSS in MiB; small timings are noisy. The main
column is the task's supplied baseline, not a newly built main binary.

| probe | main (bound; s; MiB where supplied) | branch before (bound; s; MiB) | after (bound; s; MiB) |
|---|---|---|---|
| nested4b | 1; ~0.13 | 1; 0.40; 44.1 | 1; 0.20; 44.1 |
| cex3 | 16 | 1; 0.41; 45.3 | 1; 0.20; 45.3 |
| twice | 32 | 1; 0.31; 44.1 | 1; 0.20; 44.1 |
| rec | 21 | 1; 0.31; 44.1 | 1; 0.20; 44.7 |
| factor_strlen | — | 1; 0.30; 47.8 | 1; 0.20; 48.0 |
| strlen256 | — | 1; 0.31; 47.3 | 1; 0.20; 47.3 |
| snprintf256 | — | 1; 0.31; 47.9 | 1; 0.20; 47.4 |
| forever_heavy | 384; quick | 384; 0.31; 46.7 | 384; 0.70; 46.6 |
| 10_bicycle_01, pointer checks off | ~2.3; ~88 MB | 1; 32.45; 935.0 | 1; 2.51; 86.2 |
| 27_exStbFb | ~40 s | 1,2,4; 1.70; 116.5 | 1,2,4; 5.31; 215.7 |

An isolated tracker repeat measured 1.70 s / 116.0 MiB before and 4.91 s /
221.2 MiB after. This is a real tradeoff, not just timing noise: ordinary
cutting changes the checks collected before solving (19 before, 6 after),
and this solver query is slower. It still retains most of the reported
~40 s main-to-branch gain; the imported performance tracker is unchanged.

All verdicts stayed the same: the counterexample probes and 27_exStbFb FAILED,
the string probes SUCCESSFUL, forever_heavy UNKNOWN through bound 384,
and bicycle UNKNOWN for unsupported pthread_create. The two new tests
incremental_folded_closed and incremental_folded_closed_twin exercise stores
and a changing counter: the endless variant retains ordinary bounds through
8, creating only one nondet store value in the first walk, while the finite
twin reaches its error after 200 iterations at bound 1. The symbol-count
expectation fails on the before binary (seven values at bound 1), so the
test detects extra folding rather than merely checking the final verdict.

Validation: `ctest -L vereda -j10 --output-on-failure` reported
`100% tests passed, 0 tests failed out of 3867`, `Total Test time (real) =
201.33 sec`; five existing cases were skipped. After strengthening the two
new tests, their focused rerun also passed (2/2). No network or fresh main
build was used; main numbers above are supplied measurements. No commits.
