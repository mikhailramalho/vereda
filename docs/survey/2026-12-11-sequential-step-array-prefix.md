# Issue 1351: sequential steps lose the array prefix

## Bisect

`git bisect start 4e10a8a4 101b64e1` in an isolated scratch worktree found
4d2c39646ec327a21045586506aef11a1859b06a (#1208) as the first bad commit.
Task 1-1 succeeds at its immediate parent c840826a and times out at 60 seconds
at 4d2c3964. Task 3 also succeeds at that parent (complete base case at bound
10001, 0.499 s). The parent refuses induction for these multiple callee loops,
so only the cheap retained base walk runs. The added steps make the reader's
inconclusive obligations dominate execution time. Scratch builds targeted only
vereda, with at most 20 jobs; runs used 60-second KILL limits.

## Findings

The reported interpretation of the log is incorrect for these two tasks on
origin/main (4efb5fc4). There are two sequential inductive steps. The writing
loop's step holds; the reading loop's step is inconclusive. At the next bound
both are resumed in that order. The log omits the selected header, making the
sequence look like a single step changing its answer. There are zero candidate
proposal or drop lines in either task's 30-second log. No held proof relied on a
dropped candidate, and no other loop dropped one. Candidate logging in this
checkout is unconditional (`Loop invariant candidate` and `Dropped loop
invariant candidate` in src/driver/main.cpp); there is no separate candidate-log
option.

`inductionHeaders` in src/walker/walker.cpp visits the two tail-recursive
functions (their tail calls become loops). `loop` dispatches each selected
header to `sequentialInduct`. Before the selected loop, `transition` havocs
loop-modified memory via `anyIteration`, assumes applicable candidates, and
walks one arbitrary iteration. For the writer this forgets the array elements
written by all its previous iterations. The reader consequently sees an
arbitrary array rather than a[i] = i % 2 (or the corresponding index relation
in task 3). Increasing the induction depth does not repair this prefix.
The writer's own step holds because it has no error check and subsequent
sequential loops are cut away while checking that step.

## Soundness of retaining held results

A candidate at a visited header is an actual hypothesis: `candidates` conjoins
it with the arrival guard. Removing it weakens the hypotheses. UNSAT under the
stronger hypotheses does not imply UNSAT under the weaker hypotheses. Keeping
such a result without proving that the removed hypothesis was unnecessary is
unsound. `kinduction_sequential_drop_false.c` documents an existing concrete
counterexample. The settled-step optimization already keeps results when the
changed header was not visited. Neither mechanism explains these tasks: their
candidate lists are empty. No invalidation change is justified by this issue.

## Attempt and scope boundary

I tried letting preceding sequential loops use the existing array summary,
while leaving selected and inner induction paths unchanged. The reduced test
still returned UNKNOWN at bound 4. The summary matcher requires one store and a
pointer base that is a global or a pre-loop alloca. The recursified writer has
both an index store and an array store through arguments. The reduced writer
has an argument-rooted array. Extending this to argument aliasing and multiple
stores, or adding quantified array candidates, requires a new mechanism and
its own soundness work. Per the task's explicit scope boundary, I stopped and
reverted the experimental production changes. No time/count rule, no candidate
retention shortcut, and no production fix is left in this worktree.

The reduced regression is retained as KNOWNBUG, expecting a proof at bound 1
on ILP32 and LP64. It currently returns UNKNOWN quickly at its explicit bound
4, so the test harness skips it. Native clang with address and undefined
sanitizers exits 0; ASAN_OPTIONS=detect_leaks=0 is necessary because this sandbox
blocks LeakSanitizer's ptrace use. Address/undefined instrumentation remains
active.

On the recursified_loop-crafted and loop-crafted tasks (30 s) main gives 6
correct SAFE, 2 correct UNSAFE and 10 timeouts; no change was kept.

Follow-up issues: #1351 stays open for keeping a preceding loop's array
contents (argument-rooted arrays, several stores) in the step. The progress
lines should also name the loop a step belongs to, which would have avoided
the misreading above.
