# Non-termination from a repeated loop-header state (#39)

Under `--property termination` Vereda could only answer TRUE or UNKNOWN: a
failed unwinding check says the bound was too small, not that some run is
infinite. `termination.prp` is `CHECK( init(main()), LTL(F end) )`, with no
fairness condition, so one reachable nonempty cycle of states is a
counterexample.

## The change

For a loop in `main` whose whole state lives in integer registers, the
walker saves the header phis at a visit picked by a fresh Boolean and, at
every later visit, claims a `NonTermination` check that the phis are equal
to the saved ones. If the solver satisfies it, repeating the same finite
sequence of nondet choices repeats the cycle forever: the state, the
branches taken and the `__VERIFIER_assume` conditions are the same on each
repetition. The driver prints `FALSE_TERMINATION` and the BenchExec adapter
maps it to `false(termination)`. A visit index stops an incremental
checkpoint replay of the same visit from counting as a cycle.

The proof needs the reached states to be exact, not overapproximated, so
the loop must pass two audits. Before any pass weakens the IR,
`recurrentRegisterInput` (`src/ir/load.cpp`) checks `main`: no arguments,
no poison-generating flags, only private integer allocas written before
read, bitwise and comparison operations, selects, casts, branches and
direct `__VERIFIER_nondet_*`/`__VERIFIER_assume` calls. It marks the
function; a marker found in the input is removed first. After preparation,
`recurrentRegisters` checks the same on the promoted IR: one loop, no
subloops, no memory left. Arithmetic is not admitted yet. Summarised,
transition-proved or `iterateRest` loops return before any further visit.

Per the user's decision of 2026-12-07, termination inputs are assumed free
of UB, including UB clang erases before emitting IR
(`termination_lasso_frontend_ub_false.c` pins this). A signed overflow still
in the input IR is refused (`termination_lasso_dead_overflow_unknown.c`).

With `--witness` no file is written: the finite violation witness cannot
express a lasso, and the run says so.

## Measurements

All 1,031 expected-false termination tasks and 64 evenly spaced
expected-true ones, unwind 1, 15 s CPU, two runs per binary in opposite
orders: six tasks go from UNKNOWN to FALSE_TERMINATION
(termination-bwb/not-02-false, ChenCookFuhsNimkarOHearn-TACAS2014-Introduction,
Madrid, WhileTrue, Ex05, Flip), none lost, no wrong verdict, and CPU was
equal (427.6 s against 427.5 s).

Follow-ups: admit unsigned arithmetic and memory objects with an exact
state, nested loops, calls and entry arguments; write a lasso witness.
