# Inductive step for a loop in a callee (#1077, first step)

On a sample of SV-COMP 2027 ReachSafety tasks ESBMC proves TRUE by its
inductive step, 35 of 58 non-TRUE Vereda runs refused the step with
"k-induction needs one unnested loop in the entry function". After Vereda's
passes the loops of those tasks fall into three shapes:

| shape | sample tasks |
|---|---|
| one loop, in a callee of main | 20 product-lines (all) |
| several sequential loops in one function | loops/string-1, sendmail_tTflag, loop-acceleration/array_3-1, array-examples/sanfoundry_24-1 |
| nested loops, or a loop whose body calls a function with loops | loops/heavy-2, lu.cmp, trex01-2, OpenSER, loop-invgen/nested9, bitvector/soft_float (4), float-newlib (2), systemc/pc_sfifo_3 |

The product-lines tasks (245 of the ESBMC-inductive set outside hardness,
eca-rers2012) call `test` from `runTest` from `main`; minepump and email
have one `while` loop in `test`, elevator one in `cleanup`. They come first.

## The shape

The functions reachable from the entry function now hold one loop between
them, without inner loops, in a function a run calls at most once.
`inductionCalls` collects the loop while it audits the calls, and
`enteredOnce` follows the single reachable call site from that function up
to the entry function; two call sites anywhere on the way refuse the step.
The audit still refuses recursion, indirect calls and threads, so the call
graph is acyclic and the call paths are all the activations.

`induct` is unchanged but for one thing. A path that leaves the loop in an
assumed iteration walks the rest of the loop's function, as before, and its
checks are still hypotheses; its return is now dropped, so the path ends
where the function returns. In the entry function nothing came after that
return. In a callee, the callers' code after the call is walked once, after
`induct`, from the merged returns, with every check checked: a return from
an assumed iteration, from the havocked state, would check there what the
iteration only assumes (`kinduction_callee_loop_safe.c` stays inconclusive
without the drop). The checked iteration's returns go on through the callers
to the end of the run.

## Soundness

Take a shortest counterexample π, and let L be the loop and F its function.
F runs at most once on π, and nothing else loops, so π is a loop-free prefix,
header visits s_1, ..., s_n of L, and between them iterations; iteration m
is the visit s_m and what follows it up to s_{m+1}, or, when it leaves L,
the rest of the run: the rest of F, then the rest of each caller. Let the
violation be in iteration m (in the prefix, m = 0).

If m ≤ k, the base case at bound k walks the prefix, iterations 1 to k and
the exits of each to the end of the run, with no other loop to cut, and
finds it.

If m > k, the havoc covers s_{m-k}. Between visits only L's body runs, with
its loop-free callees; F's frame and the callers' frames are those of the one
activation. So at s_{m-k} every object L does not write, every SSA value of
F defined before L, F's arguments and the callers' state are as at s_1,
which the prefix walk binds, and `anyIteration` makes what L writes, and
the header phis, arbitrary. Iterations m-k to m-1 of π take the back edge
without a violation (π is shortest), so under π's choices their hypotheses
hold, and the dropped returns are not on π. Iteration m is the step's
checked iteration; its violation, in L, in the rest of F or in a caller
after the call, is a checked check. The step is satisfiable.

So an unsatisfiable step and base case leave no counterexample. A
satisfiable step only asks for a larger bound; it never gives FALSE.

A function called twice is refused. Its second activation would reach the
header with iterations of the first behind it: the havoc and the hypothesis
count are per activation, and the first activation's checked iteration is
not a predecessor of the second's.

## Tests

`kinduction_callee_loop_safe.c` proves at k = 1 an assertion after a
two-level call chain that holds only for the checked iteration's exit.
`kinduction_callee_loop_false.c` (the assertion in the callee's loop fails
in iteration 201) and `kinduction_callee_suffix_false.c` (the assertion
after the call fails once the loop ran 200 times, so the checked
iteration's exit must reach it) stay UNKNOWN up to bound 4.
`kinduction_callee_twice_false.c` calls the function twice and is refused.
All run at `-m32` and `-m64`, and natively under ASan and UBSan (64-bit with
clang, 32-bit with gcc); the three false programs fail their assertion
natively. `tests/kinduction_incremental.cpp` now also compares resumed and
fresh step formulas at bounds 1, 2, 4 and 7 with the loop in a callee and
the exit assertion in main. The imported esbmc-k-induction/kinductor_01, a
safe rotation of three values in a callee's loop that ESBMC leaves UNKNOWN
without its hint, is now proved at bound 4 and re-marked SUCCESSFUL.

## Measurements

`--property unreach-call --k-induction --max-k-step 3`, 60 s, two at a time,
local machine: the 20 product-lines tasks of the sample, 100 more drawn
(seed 3) from the 245 ESBMC proves by induction, and the 55 sample tasks
outside product-lines, hardness and eca-rers2012. Base is 0837b063 (#1092).

| tasks | binary | TRUE | UNKNOWN | TIMEOUT | wrong |
|---|---|---|---|---|---|
| 120 product-lines | base | 0 | 120 | 0 | 0 |
| 120 product-lines | this | 46 | 74 | 0 | 0 |
| 55 small directories | base | 32 | 23 | 0 | 0 |
| 55 small directories | this | 32 | 23 | 0 | 0 |

The 46 are proved at k = 1 or 2 in at most 0.7 s (36 minepump, 6 elevator,
4 email). Of the other product-lines tasks, 60 end with an inconclusive
step at k = 3: the step from a havocked state reaches states the program
cannot (a negative water level, a stopped system with the pump on) and needs
invariants (#35); ESBMC's inductive step on these tasks has its interval
analysis. 14 email tasks are refused for `printf` in the loop, an external
call the audit does not admit. On 29 product-lines tasks expected FALSE
for unreach-call, 26 end FALSE (5 after an inconclusive step at k = 1 or 2)
and 3 email tasks UNKNOWN (printf); none ends TRUE.

The small-directory tasks keep their verdicts: 16 are refused for the
shapes below, 3 longjmp tasks for an external call, 2 floats tasks for a
lifetime-changing intrinsic.

## Remaining shapes

Several sequential loops. A step per loop L_j could abstract each loop
before L_j by its transition (havoc and one iteration with assumed checks,
exits only), assume the checks between, walk L_j's first k iterations from
that over-approximated arrival with every check checked (a counterexample
in an early iteration of L_j after a long earlier loop is in no base case),
then the usual step, and end the paths that reach a later loop. That needs
a step and a retained solver per loop in the driver.

Nested loops and loops in callees of the loop body. The inner loop's state
across outer iterations must be covered at the outer header, and the inner
loop either unrolled in each outer iteration (sound only when bounded, with
its unwinding check kept) or abstracted by its transition.

Follow-up issues: #ISSUE1 (sequential loops), #ISSUE2 (nested loops and
loops in callees of the loop), #ISSUE3 (printf in the loop).
