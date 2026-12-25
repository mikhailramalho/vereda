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

The search starts when the strengthened step fails, for the loop that blocks, its
inner loops and the loops before it. One step runs two iterations from an arbitrary
state, with the loop's candidates assumed and checked. Each pair (last way,
this way) of each branch is one check of it: at most (w + 1)^2 for w ways, as
"not reached" counts too. A pair is missing if its check holds along with
every other obligation of the step. Nothing is guessed from the runs seen so
far, so a pair that happens only late is not cut.

Only the end of an iteration is cut, so exits halfway stay.

A split is kept only while its steps prove the program. If a round of steps on
it is inconclusive, the steps go back to the original at the same bound, so the
split costs one round and changes nothing after it. Each split starts from the
original, one between two bounds of the base case, and each is tried once. Two
weaker rules were measured and dropped. Keeping a split when the analyses
propose a claim for one of its loops made `kinduction_heap_traversal` wait for
a base prefix it did not need. Keeping one when it proves a claim that the
whole loop lacks also kept splits on three OpenSSL tasks, whose proofs had no
use for the claim, and needed more code. No gained task needs two splits at
once; a program that does is not proved. The inner cuts a split adds do not
move the base forward: when they did, `s3_srvr_1a` went from 1 s to no answer.

The base case stays on the original program. A step checks the first iterations
of its own loop, so the base must cover only runs that enter no loop with an
open step. Those pass each copied header at most once, and a proof waits until
the bound reaches the number of copies.

Correct answers at 60 s of CPU time per task, with the competition wrapper's
bounds, against main at acd2b881c; there was no wrong answer:

| tasks | main | split |
|---|---|---|
| Loops, safe, unsolved in an earlier nightly (88) | 2 | 11 |
| Loops, safe, solved in it (97) | 90 | 89 |
| random, Loops and ControlFlow (40) | 33 | 33 |

Gained: `phases_1-1`, `half`, `benchmark05_conjunctive`, `Mono1_1-2`,
`mono-crafted_6`, `_11` and `_13`, `nested_delay_nd`, `ddlm2013`. The
one fewer in the second row, `lcm1_valuebound5`, runs close to the limit: it
splits nothing, and alone it takes 50 s and the same instructions on both.
Tries that prove nothing cost time: the simplified `s3_clnt_1` and
`s3_srvr_1a` go from 1 s to 5 s, mostly the search for missing pairs, and
`prod4br-ll_valuebound50` from 39 s to 68 s. The two `mod3` tasks of the first
experiment stay open. Branches with a missing pair are tried in program order,
whether or not the failing check depends on them. Threads, parallel k-induction
and functions entered by several paths are left out.

Follow-up issues: none
