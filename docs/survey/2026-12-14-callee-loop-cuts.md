# A call can hide the back edge of its caller's loop

[Sequential](https://github.com/mikhailramalho/vereda/actions/runs/49194987517)
and [parallel](https://github.com/mikhailramalho/vereda/actions/runs/49194990460)
induction ran c53ae6ea on sv-benchmarks eb5dbd4c. Together they reported
TRUE on 11 unsafe softsign and four unsafe tanh tasks. Main c3e223da gave
TRUE at bound one in both modes on all 15. For each original ILP32 input,
linking a definition of __VERIFIER_nondet_float returning -1.0f and
running it reached the assertion in reach_error. The local builds used
Clang 23.1.6 with floating-point contraction off for native execution.

## Why the step missed the assertion

In softsign_w32_r1_case_0_unsafe the base walk stopped inside a call
to the matrix routine. The walker resumed the enclosing loop at its
next iteration and took a fresh count of truncated paths. The check
added in #1672 could no longer see the cut. The driver retired the
forward loop in k2c_simpleRNN. In the last step queries for the other
two loops, the violation condition for reach_error was literally false.

Keep the count from the loop's entry in its frame across calls. Restore
the counter with the checkpoint so cuts in a discarded suffix do not
count against a resumed prefix. For an immediate checkpoint the cut
that created it belongs to that discarded suffix.

The regression uses a bound cap of five so folding cannot finish both
calls before the first step. In sequential mode main proves the false
case at both widths. The fix finds the error and proves its safe twin
at both widths in both modes. Parallel main can already find the error
when its base worker wins the race.

## Replay on the corrected walker

All 30 local main runs retired loop 1 at bound one. None of the 30
corrected runs did. With a 150 second wall limit and a 6 GiB per-process
address-space limit, parallel induction found three counterexamples.
The other 27 runs reached the time limit, including eight parallel runs
where a worker also reported memory exhaustion. No run reported TRUE.
The limit and machine load differ from CI. Only the three counterexamples
count as correct answers. Follow-up issue #1821 tracks the remaining cost.
