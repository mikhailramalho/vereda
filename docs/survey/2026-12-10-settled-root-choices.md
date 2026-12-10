# The step's root pointers under the path's facts (#1411)

Follow-up of #1383. The inductive step refused 16 of 72 NoOverflows-Memory tasks with
"a loop write whose base may be null or outside the program": the loop writes through
the result of a `malloc` that the program tested against null.

## Which follow-up to take

With the binary of #1409 (57a0af68), 30 s, two runs at a time, the first thing that
stops each task: the 23 NoOverflows-Memory tasks #1409 leaves, and 60 tasks drawn at
random (seed 1383) from those Vereda timed out or ran out of memory on in BenchExec run
48519044651, for NoOverflows-ControlFlow (325 such tasks) and ReachSafety-Arrays (258).

| first obstacle | Memory, 23 | ControlFlow, 60 | Arrays, 60 | issue |
|---|---:|---:|---:|---|
| a loop write whose base may be null or outside the program | 10 | 0 | 19 | #1411 |
| a loop transition writing an object that may hold pointers | 5 | 0 | 0 | #1412 |
| k-induction needs one unnested loop, entered once | 4 | 2 | 3 | #1413 |
| k-induction with an external call in the loop | 2 | 0 | 5 | |
| k-induction through recursion | 0 | 6 | 0 | |
| k-induction with a lifetime-changing intrinsic | 1 | 0 | 0 | |
| the step runs and is inconclusive | 1 | 16 | 32 | |
| no step answer within 30 s (the first step's solve, mostly nla-digbench) | 0 | 36 | 1 | |

#1411 is first on 29 of the 143, three times the next. What comes after it was measured
with the change below: of the 10 Memory tasks 6 are then proved by k-induction at bound
1 (pnr2 to pnr5, skipped, skippedu) and 4 reach an inconclusive step; all 19 Arrays
tasks reach an inconclusive step, since their assertions are about the contents of the
array (array-fpi sums, `a[i] == 0` for all i), which needs invariants over contents, a
new mechanism. So the count that matters is 6 answered, and 23 moved from a refusal to
the same place as the 49 tasks of the last row but one. #1410 would answer 3 of those
same 6 and one other task; #1412 and #1413 have 5 and 9 first refusals, with sorts and sums of array
elements behind them.

## The cause

`allocateHeap` binds malloc's result to `ite(ok, object, null)`. Where the program tests
the result (`failureExits`), `ok` is `Memory::fits(size)`, `size <= PTRDIFF_MAX`. In
these programs the size is `4 * n` after `n < 100000`, so the branch `p == 0`, which is
`!ok`, folds to false under the path's facts (the ranges `Encoder::assuming` reads), and
the path's guard never gets `ok` as a conjunct. Facts fold Boolean values only, on
purpose, so the pointer stays a choice. `Memory::loopScalarObjects` prunes a choice only
by `Terms::entails(guard, c)`, which is structural, finds neither `ok` nor `!ok` in the
guard, walks the null arm and refuses.

## The change

`anyIteration` takes the facts common to the arrivals it covers. A root pointer of the
loop's writes that is a choice whose condition those facts settle
(`Encoder::assuming`) is replaced by the arm they pick, before
`Memory::loopScalarObjects` reads it; a condition they do not settle leaves the root as
it was.

## Why it is sound

The roots are used for one thing: the set of objects the pre-state havocs, which must
hold every object an iteration may write through that root. A root is an argument, or a
load or call that dominates the header and is bound before the loop, so its term is the
same at every header. A fact is a truth about terms on every run that takes the path it
was learnt on, and terms do not change value. The facts used are those common to all
arrivals, so on any run that reaches the header, and so at each later header of that
run, the condition has the value the facts give it and the root is the arm picked. The
other arm is a value the root never has there, and its objects are not ones the loop
writes through it. This is the pruning `loopScalarObjects` already does with the guard,
with the walk's own knowledge of the path in place of a structural test. The iteration
itself still walks the write through the unchanged pointer, with its checks.

Must stay refused, and does (tests below): a malloc nothing tests, whose `ok` holds a
fresh `malloc_succeeds` no fact settles; and a tested malloc whose size nothing bounds
(`4 * n` for any unsigned n on 32 bits), where the null arm is real.

## Results

On main f097650d plus this change, 30 s: of the 16 NoOverflows-Memory tasks with this
refusal, 12 are proved by k-induction (all true, as expected) and 4 reach an
inconclusive step; main answers none of them. Tests: `kinduction_malloc_checked_safe` (proved by k-induction, was
refused), `kinduction_malloc_checked_false` (still FAILED), and the two refusals,
`kinduction_malloc_unchecked_refused` and `kinduction_malloc_size_refused`.

A step that now runs takes time at each bound that the base case had before. No task
of the samples lost an answer, but none of them had one; a full run of the three
categories would show any false task found later than before.

Follow-up issues: none filed by the agent. Candidates: invariants over array contents
for the 19 + 32 ReachSafety-Arrays tasks whose step is inconclusive; malloc in the loop
body (7 first refusals).
