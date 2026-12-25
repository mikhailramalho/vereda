# The affine domain replaces two equality recognizers

Recorded 2026-12-25.

Several producers proposed linear facts at loop headers by matching the shape
of an update: `differences.cpp` paired phis with equal steps,
`path_equalities.cpp` listed the paths of one iteration, and `recurrences.cpp`
proposed the low bits of each phi with an even stride. The affine hull
(`affine.cpp`) and the octagons derive most of these facts for every loop. To
see which recognizers they cover, each was switched off alone and 455 runs of
177 regression tests were repeated.

| Recognizer | Runs that used it | Verdicts lost without it |
| --- | --- | --- |
| path equalities | 36 | 0 |
| low bits of a phi | 39 | 0 |
| phi differences | 18 | 0 |
| sequential ranges | 4 | 2 |
| unsigned guard bounds | 18 | 4 |
| remainders and conditional counts | 88 | 5 |
| phi slopes proposed at the start | 54 | 4 |
| decreasing distances with exit bounds | 12 | 8 |
| count bounds | 17 | 10 |

The first three are gone. The rest stay: they compare a counter with a symbolic
limit in unsigned or signed order, or use a remainder that holds only because a
branch rules out wrapping. An octagon keeps the wrapped difference of two
values within constants, so it cannot state `sum <= i <= n`.

## What the affine domain needed

Two gaps showed up in small variants, not in the tests. The domain gives a value
it does not model a coordinate of its own, so in `x += a * b; y += a * b;` the
two products looked unrelated. Equal pure expressions over the same operands now
share the coordinate of the one that dominates the others. And equalities at an
inner loop's header were thrown away when the blocked step had not yet cut that
loop. They are now kept, as the path equalities were.

The low bits of a global with an even stride are still proposed by
`recurrences.cpp`: neither domain follows a callee's loop that changes one. They
now use the largest power of two that divides the stride, not only the parity
when the stride is no power of two.

One case is lost. Two selects with the same condition whose arms differ, such as
`a = c ? a + 1 : a; b = c ? b : b + 1;`, no longer give `a + b == i` when they
reach the analysis as selects. C compiles these to branches, which work. In
hand-written IR the earlier passes rewrite the selects, and the program was not
proved before either.

## Tasks

40 sv-benchmarks tasks on which a removed recognizer proposed something, 60 s of
CPU each, compared by user instructions.

| | Before | After |
| --- | --- | --- |
| Proved | 29 of 40 | 30 of 40 |
| Giga-instructions on tasks both prove | 216.9 | 220.4 |

The new one is `loops-crafted-1/iftelse.c`, in each of four runs. No task was
lost. `sumt6.c` ends close to the limit and was proved in one of the four runs;
it is not counted. Equalities of counters with a common, not constant, step now come
with the later candidates, after a first step fails, so a program that needs one
solves one more step.

Follow-up issues: none
