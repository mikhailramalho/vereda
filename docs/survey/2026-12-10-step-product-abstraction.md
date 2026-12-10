# Products of two non-constant terms are unknown functions in the inductive step

Issue #1349: after #1197 ran the inductive step for no-overflow, 147 tasks
answered in about 0.1 s timed out, 120 of them in nla-digbench-scaling.

## Diagnosis

Six tasks (ps3-ll_valuebound1, cohencu-ll_valuebound5, sqrt1-ll_unwindbound10,
bresenham-ll_unwindbound2, geo1-ll2_unwindbound1, ps6-ll_unwindbound5) all
stop in the first step solve, at k = 1. `reach_error` calls the noreturn
`__assert_fail`, so under no-overflow a failed `__VERIFIER_assert` ends the
path, and the step assumes the asserted polynomial identity (for ps3,
`6x - 2y^3 - 3y^2 - y == 0` over havocked 64-bit values) in every iteration.
The query is then a nonlinear theorem over 64-bit bit-vectors, which
Bitwuzla neither proves nor refutes. The base case never meets it: the loop
state is concrete there, every overflow check folds, and only the unwinding
check is left. Without the asserts, or with `x >= 0` in their place, the
step is satisfiable in 0.03 s and the base case answers at bound 3; with the
assert and a linear loop body it still hangs.

No exact reordering covers the tasks. With `--max-inductive-step 0`, 23 of
them finish by complete unwinding at bounds from 3 to 65535; SCEV knows the
trip count for the unwindbound tasks but not for the valuebound ones.

## Decision

The user chose to abstract: in the step, a product of two non-constant
terms, and its signed or unsigned overflow test, is an unknown function of
its operands, one function per operation and width, built where divisions
are (`Terms::build`, enabled by `Terms::abstractProducts`). Equal operands
give equal results; there are no other axioms. A product with a constant
operand, and whatever Terms folds to linear form, stays exact. Unlike
divisions, products are never refined: a satisfiable abstract step is
inconclusive. The base case is unchanged. The abstraction only adds
behaviours to the step, so a step that holds still proves the property, and
no satisfiable step is read as a counterexample; a candidate it refutes is
dropped, which is sound and may cost a proof.

Divisions keep their refinement: when the abstract step is satisfiable and
has divisions, it is solved again with their exact equations.

Not adopted: running the base case and the step side by side (exact, but a
rewrite of the round), racing two binaries from vereda.py (doubles the base
case's CPU time), and a step budget (a heuristic).

## Measurements

Base 2ead7bb2, single runs on the loaded main machine, cores 20-29, at most
two verifiers at once, 60 s limit, each task's data model, `--incremental-bmc
--k-induction --property-file no-overflow.prp`. Times are not a performance
claim.

Lost tasks, a sample of 23 from the 117 that the ControlFlow and Recursive
artifacts of runs 48449600270 and 48201060957 name: before, 0 answered.
After, 15 are SUCCESSFUL by complete unwinding (bounds 3 to 127) and 8 are
not. The 15 are slower than before #1197: the step now ends, but each bound
still pays for one, and its cost grows with the bound (ps3-ll_valuebound20:
0.07 s at k = 1, 0.3 s at 3, 2 s at 7, 34 s at 15). Seven still time
out: cohencu-ll_unwindbound20 and _valuebound20, freire2_valuebound50,
ps5-ll_unwindbound100, nla-digbench ps3-ll and sqrt1-ll, and
recursified_ps5-ll. The eighth, HeizmannHoenickeLeikePodelski-ATVA2013-Fig1,
has no products and runs out of memory in the step at k = 16383. In an
experiment (not kept) that also made products with a constant operand
unknown, cohencu-ll_unwindbound20 answered in 8.5 s, so the exact constant
products and their overflow tests are what keep the later steps slow.

Gained tasks, a sample of 28 of the 155 the same artifacts name: 27 are
still SUCCESSFUL. nla-digbench/ps2-ll is lost: its step at k = 1 held in
38 s with exact products (`2x - y^2 - y == 0`), and is now inconclusive at
every bound.

Suites: tests/vereda and esbmc-k-induction give the same verdict on every
test; none needed exact multiplication in the step.

The two new regressions (`kinduction_nonlinear_assert_safe`, `_false`) ran
natively with address and undefined sanitizers at 64 bits for k = 0, 1, 2:
the safe one is clean, the false one reports only the intended overflow at
k = 2. The 32-bit sanitizer runtime is not installed here. The safe test
timed out before the change; the false one was already FAILED, since its
overflow makes the step satisfiable at once, and stays to show the unknown
products hide nothing from the base case.

Follow-up issues: #1363 revisits the decision (refinement, constant
products); #1196 covers inconclusive steps delaying the base case, which is
what the remaining timeouts are.
