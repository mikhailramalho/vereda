# Reachability queries on long unrolled loops

Recorded 2026-12-10.

Issue #1345: under `--no-incremental-bmc` without `--unwind`, the `entail`
probe of 2026-12-09-encoder-fact-walks.md walked in 0.09 s at 1,000
iterations and 37.8 s at 2,000.

## What the walk asked

Without `--unwind`, `loop()` in `src/walker/walker.cpp` asks the solver before
each iteration whether the header can still be reached (`unreachable()`), and
stops unrolling at the first UNSAT. Three cases skip the question: the first
64 iterations of a loop SCEV counts exactly, an entry guard that has not
changed, and every iteration of a loop whose constant maximum count is at
most `MaxBoundedUnroll` (1,024) and whose work fits `MaxBoundedInsts`.

So the jump is not at iteration 1,024 of a walk: a loop of 1,024 iterations
is asked nothing, and one of 1,025 is asked 1,025 times, from the first
iteration on. The probe (a `for` over a constant N, an early `return` on a
nondet per iteration, a store through a pointer a nondet picks):

| N | walk before | walk after |
|---|---|---|
| 1,000 | 0.058 s | 0.058 s |
| 1,024 | 0.059 s | 0.059 s |
| 1,025 | 6.97 s | 0.33 s |
| 1,200 | 9.54 s | 0.38 s |
| 2,000 | 26.4 s | 0.63 s |
| 16,000 | not run | 5.2 s |

One run each on a loaded machine: read the ratios.

Each early exit adds a conjunct to the header's guard, so the guard of each
iteration is a new term and the memo of answers in `unreachable()` never
hits. Each query hands Bitwuzla the whole guard as an assumption. The
profile at N = 1,200 is flat and all inside `checkSatAssuming`: Bitwuzla's
preprocessing passes over the assumption (`PassRewrite`,
`PassEmbeddedConstraints`, node copies) and CaDiCaL's search with it
(`propagate`, `search_assume_decision`, `decide`). Nothing is kept between
two queries but the bit-blasted nodes, so a query costs time linear in the
guard (7 ms on average at N = 1,025, 13 ms at 2,000), and the walk is
quadratic.

## The change

Past iteration 16 the walk asks at steps of a sixteenth of the iteration
number (16, 18, 20, ..., 32, 35, 38, ...) in place of every iteration. That
is 79 queries for 1,200 iterations.

No verdict depends on it. A path reaches iteration i + 1 only through
iteration i, so once the header is unreachable it stays so, and the next
query asked stops the loop: the walk never goes on for more than a sixteenth
of the loop's length past its end. The iterations walked in between have an
unsatisfiable guard; their checks and stores are under that guard, as are
those of every iteration the three cases above already walk unasked.
Loops that end within 16 iterations are asked what they were.

What it costs: up to i / 16 iterations walked that the solver would have cut,
and their terms in the formula. A loop that an unasked iteration makes the
walker give up on (`Unsupported`) would now be UNKNOWN; none in the Vereda
suite does.

Tests: `loop_reach_query_spacing` (the probe at 1,500 iterations, between
the 9.5 s and 26 s rows before), `loop_reach_query_late_stop` and `_false` (a loop only the solver
ends, at 36 iterations, walked to 37).

## Not adopted

Asking nothing up to SCEV's constant maximum count, as below 1,024: a loop
counted to 2^31 that the solver ends after ten iterations would unroll
without end.

Using the model of the last SAT answer to settle the next guard without a
query: the new conjunct is over a symbol the model does not have, and for
`while (nondet())` the default value 0 makes it false, so the query is made
anyway.

Asserting each guard once under a fresh literal so the solver keeps its
work: each guard is still preprocessed whole, and the assertions stay in the
solver for the final solve (#452).

## Left as it is

The step is per `loop()` call. An inner loop entered anew by each iteration
of a long outer loop asks from its own first iteration each time, over the
outer loop's guard; so does the recursion depth test in `enter()`. No task
was found that shows either.
