# Split a loop by the way a branch last went

Recorded 2026-12-25. Issue #2652: a loop such as
`while (x < c2) if (x < c1) x++; else x += 2;` has two phases, each with a
simple invariant. The loop as a whole has none, so the step fails.

First trial, by hand, on `Mono1_1-2`, `mono-crafted_11`, `half` and
`benchmark05_conjunctive`. A variable for the last way, with a check that the
missing pair of ways never happens, proves none. The same with the right facts
written in for each value proves all four, and so do real copies of the loop
without any added facts. The analyses find the facts in a copy, some of them
about the value a phase starts with, which one loop does not have. So the
split makes copies.

It starts when the strengthened step fails, for the loop that blocks, its inner
loops and the loops before it. One step runs two iterations from an arbitrary
state, with the loop's candidates assumed and checked. Each pair (last way,
this way) of each branch is one check of it: at most (w + 1)^2 for w ways, as
"not reached" counts too. A pair is missing if its check holds along with
every other obligation of the step. Nothing is guessed from the runs seen so
far, so a pair that happens only late is not cut.

Only the end of an iteration is cut, so exits halfway stay. A split is kept if
the analyses propose a claim for a loop it made. Without that test three
`prod4br` tasks were lost: their copies had no claims and harder steps.

The base case stays on the original program. A step checks the first iterations
of its own loop, so the base must cover only runs that enter no loop with an
open step. Those pass each copied header at most once, and a proof waits until
the bound reaches the number of copies. The base advances between two splits.

Correct answers at 60 s per task, with the competition wrapper's bounds; there
was no wrong answer:

| tasks | main | split |
|---|---|---|
| Loops, safe, unsolved in the last nightly (88) | 2 | 11 |
| Loops, safe, solved in it (97) | 95 | 95 |
| Loops, unsafe (209) | 162 | 162 |
| ECA, ControlFlow, Heap, drivers (40) | 40 | 40 |

Gained: `phases_1-1`, `half`, `benchmark05_conjunctive`, `Mono1_1-2`,
`mono-crafted_6`, `_11` and `_13`, `nested_delay_nd`, `ddlm2013`. The two `mod3`
tasks of the first experiment stay open. Branches with a missing pair are tried
in program order, whether or not the failing check depends on them. Threads,
parallel k-induction and functions entered by several paths are left out.

Follow-up issues: none
