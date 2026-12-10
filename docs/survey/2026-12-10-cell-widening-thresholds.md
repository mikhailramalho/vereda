# Widening a cell at the constants the program compares it with (#1384)

BenchExec run 48519044651 (main at 7ce3aa8a, `--incremental-bmc --k-induction`,
60 s) left 65 unreach-call tasks of ReachSafety-Combinations and
ReachSafety-ProductLines unanswered that ESBMC answers in under 7 s. They are
three families, each with one cause.

| Family | Tasks | Expected | Cause |
|---|---|---|---|
| product-lines/minepump_spec{3,5}_* | 32 | true | the interval analysis loses `waterLevel in [0,2]`, which the inductive step needs |
| combinations/pals_lcr.N.1.ufo.BOUNDED-2N.pals+Problem12_label* | 25 | false | the bug is in round 2N of a constant-trip loop; an earlier bound has a check of the other half that the solver does not finish |
| combinations/square_{4..7}+soft_float_{1,4}-3a | 8 | false | the violated claim is asked after a float claim of the other half that the solver does not finish |

## The mine pump

`test()` loops forever; each round may call `waterRise`
(`if (waterLevel < 2) waterLevel++`) and then `timeShift`, which lowers the
level when the pump runs (`if (waterLevel > 0) waterLevel--`), starts the pump
when `!(waterLevel < 2)`, and reaches the error if the pump started with
`waterLevel != 2`. The property holds because `waterLevel <= 2`, and no k makes
it inductive without that: the methane alarm can hold the pump back for any
number of rounds. ESBMC proves these with its interval analysis and the
inductive step at k = 3.

Vereda's step ran at every bound and was inconclusive at every one (143 to 301
bounds in 60 s, each walk and solve well under a second). Its interval
analysis printed `@waterLevel in [0,-2147483648)`, or nothing for it. The
analysis widens a growing range to the next threshold, and the thresholds were
the constants compared with in the function being analysed. `test()` compares
only with 4 and 0, and `getWaterLevel()` with nothing, so at `test()`'s loop
header and as those callees' input the level went past 2. Narrowing cannot
return from there: 3 is a fixpoint of `if (waterLevel < 2) waterLevel++`.

## The change

`intervals.cpp` now also keeps, for each tracked global cell, the constants a
load of that cell is compared with or switched on anywhere in the module, and
their neighbours. Widening a cell, at a loop header, as a callee's input or as a
recursive summary's result, stops at the nearest of the function's thresholds
and the cell's. Phis and arguments are widened as before.

The intervals remain candidates that k-induction checks before using, so a
wrong one cannot change a verdict; the analysis is still a sound abstract
interpretation, since a threshold only chooses where an over-approximation
stops. A cell compared with c constants can now take up to 3c widening steps
where it took one or two.

Not adopted: thresholds of the whole module for every value. It proved the
same 32 tasks, but in an eca-rers program every cell would step through every
other cell's constants.

## Measured

On the loaded development machine, so times are rough.

The 32 minepump tasks: all `VERIFICATION SUCCESSFUL`, "Proved by k-induction at
bound 1", under 1 s each including clang (60 s timeouts before).

All 597 tasks of ReachSafety-ProductLines at 60 s against the CI run: 265
false and 259 true answers unchanged, 32 timeouts now true, 41 still time out
(elevator_spec13 9, minepump_spec1 8, spec2 16, spec4 8). No wrong answer.

The cost is in eca-rers programs, whose state cells now get tighter true
candidates that the inductive step must prove through `calculate_output`.
Problem12_label53: `@a24 in [7,16)` and `@a7 in [7,-2147483648)` became
`[13,16)` and `[12,15)`; the run is still proved at k = 1, but the step's
solve went from 38 s to 76 s (measured twice, side by side). Of 21 ECA tasks
the CI run answered in 3 to 25 s, run on base and head side by side at 120 s,
all 21 verdicts are the same; three were about twice as slow on a second run
too (Problem12_label53 39 to 77 s, Problem18_label40 41 to 74 s,
Problem10_label48 17 to 27 s), four were a fifth or more faster
(Problem18_label02 32 to 25 s, Problem18_label26 30 to 24 s,
Problem16_label19 25 to 20 s, Problem10_label12 16 to 13 s), and the summed
time went from 491 s to 565 s. The CI run answered 24 ECA tasks in more than
30 s; those are the ones a slower step could push past 60 s, and the ECA set
has to be measured on the box before this is merged.

## The other two families

Not changed here. In the same CI run pals_lcr.{4..8}.1 alone are false within
2 s and Problem12_label{01,02,04,05,09} alone time out; soft_float_{1,4}-3a
alone are false in 0.1 s and square_{4..7} alone time out. In both
combinations the claim Vereda cannot decide stands before the one that is
violated.

For square+soft_float both claims are open at bound 1, and `solver::decide`
asks them one at a time. ESBMC asks one formula with every claim and gets a
model in 0.1 s; so does Vereda's first query under `--multi-property`, which
asks the disjunction.

For pals+Problem12 the violated assert is in round 8 to 16 of
`for (i2 = 0; i2 < 2N; i2++)`. ESBMC unrolls that loop in full at k = 1.
Vereda cuts it at the bound, since its body leaves a claim open (#1356 covers
only bodies that leave none), and at bound 7 the eca half's check does not
finish (over 270 s for N = 5), so the bound the bug needs is never reached.

Follow-up issues: none filed (listed in the pull request for the maintainer).
