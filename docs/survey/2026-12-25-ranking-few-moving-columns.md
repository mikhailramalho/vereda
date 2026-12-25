# Ranking synthesis: cancel samples among few moving columns

The termination prover tries a linear ranking of each loop before it walks
the program. A ranking weighs the loop's columns, each read as unsigned and
as signed. The synthesis takes a transition as a sample, solves a linear
program for weights that fall on every sample, and asks the solver for a
transition on which they do not. It gives up when the samples leave no
weights, which means that some of them, each repeated a number of times,
add up to zero.

On the `seq-mthreaded/pals_*` tasks (#2671) it practically never got there.
The solver's transitions start from an arbitrary state and change almost all
of the 16 to 85 columns at once, so few of them cancel. The weights spread
over up to 32 readings, and each check multiplies them all.

## Change

One reason that no rank exists is enough, and it may use any transitions of
the loop. Most columns of these programs can rest while a few mode bits and
round counters cycle. When no single column ranks a component, the synthesis
now starts its samples afresh and keeps a set of moving columns, empty at
first. It asks first for a counterexample in which only those columns
change. If there is none, it asks among all transitions, and lets each other
column rest if it can. The columns that cannot join the set. The set grows
at most once per column. The weights use the moving columns alone, which
keeps the products small.

The search for single columns is unchanged. A component is still accepted
only when the solver finds no counterexample among all transitions, and a
refusal still only skips this method. The number of rounds between two
growths of the set is finite but has no bound in the number of columns.

## Measurements

| `seq-mthreaded` task (`UNBOUNDED`) | expected | before | after |
| --- | --- | --- | --- |
| pals_floodmax.3 | false | none | false, 7.9 s |
| pals_floodmax.3.1 | false | none | false, 8.8 s |
| pals_floodmax.3.2 | true | none | true, 0.3 s |
| pals_floodmax.4 | false | none | false, 20.3 s |
| pals_floodmax.4.1 | false | none | false, 23.0 s |
| pals_floodmax.5.4 | false | none | none, at bound 293 |
| pals_lcr.3 | false | none | false, 40.0 s |
| pals_lcr.4.1 | false | none | false, 54.7 s |
| pals_lcr.7 | false | none | none, at bound 429 |
| pals_lcr-var-start-time.3.1 | false | none | none, at bound 493 |
| pals_opt-floodmax.3 | false | false, 12.5 s | false, 7.4 s |
| pals_opt-floodmax.4 | false | none | false, 19.4 s |

The three without an answer now spend their time in the walk: their round
counters wrap after some 500 iterations, and only then does a state repeat.

On 80 tasks of ten other families that the ranking proves, every verdict
stays, and the CPU time is 16.2 s before and 16.7 s after in total. No task
differs by more than a quarter of its time plus 0.05 s.

The two new regression tests take 7.5 s and 7.9 s before and 0.9 s and
0.7 s after.

A limit of 60 s of CPU time applied to each task.

Follow-up issues: none
