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

Two selects with the same condition whose arms differ, such as
`a = c ? a + 1 : a; b = c ? b : b + 1;`, no longer give `a + b == i` when they
reach the analysis as selects, but such programs are proved with and without the
change.

## Many counters

Loops with 10 to 100 counters that share a nondet or conditional step were lost
at first, for two reasons. The equalities came only after the first step had
failed, together with the octagon candidates: 2,532 checks for 50 counters
against 50 before. And the reduction cancelled the constant first, which tied
`x + 1`, `x + 2`, ... by growing multiples such as `7*x8 - 8*x7 + x0`. The
reduction now solves for the values the loop changes and leaves parameters and
the constant on the other side. Counters that get the same expression over the
others are tied to each other directly.

The plain differences `x - y = c` now go in before the first step and the other
equalities at the retry, which is the split the removed producer had. Proposing
all of them at the start was tried and not kept: `sumt5.c` was lost and the 40
tasks below took 391 giga-instructions.

User instructions in billions at 64 bits; 32 bits gives the same numbers.

| Counters and update | Before | After |
| --- | --- | --- |
| 30, multiples of one nondet step | 2.5 | 4.4 |
| 50, multiples of one nondet step | 12.0 | 10.6 |
| 100, multiples of one nondet step | 76.0 | 34.9 |
| 100, step chosen by a branch | 55.8 | 55.8 |
| 100, conditional increment | 55.9 | 56.0 |

The affine analysis therefore runs before the first bound of every sequential
induction. It takes about 6 s on the i915 drivers, the largest tasks tried, and
under 0.1 s on the RERS programs tried.

## Tasks

40 sv-benchmarks tasks on which a removed recognizer proposed something, 60 s of
CPU each, compared by user instructions.

| | Before | After |
| --- | --- | --- |
| Proved | 29 of 40 | 30 of 40 |
| Giga-instructions on tasks both prove | 217.3 | 220.9 |

The new one is `loops-crafted-1/iftelse.c`. No task was lost.

Follow-up issues: none
