# Keep the comparisons a path's facts do not settle (#1382)

Recorded 2026-12-10. Base f097650d. Local runs on cores 30-34 of a loaded
machine: they show which tasks end, not how fast.

## What was slow

72 ReachSafety-Hardness tasks that ESBMC proves in 1 to 12 s got no answer in
60 s (`--incremental-bmc --k-induction`, BenchExec run 48519044651). All are
generated programs of one shape: `step()` assigns twenty-odd globals under
conditions holding 32-bit products, divisions and float arithmetic, and
`property()` reads the same requirements back as `cond ? var == expr : 1`.
On the 20 tasks run with the base binary, IR preparation and the walk take
under 0.02 s each; 13 never end the base solve at bound 1 and 7 never end the
inductive step at k = 1. The formulas are 25 to 75 KB.

## Cause

Every load's value goes through `Encoder::assuming`, and `Terms::assumed`
rebuilt each comparison the path's facts could not settle over operands as
the path sees them. In `kloop_50_1loop_file-8`:

    var_1_9  = c ? (var_1_11 ? var_1_12 : 0) : 1;
    var_1_17 = (var_1_4 * var_1_9 < var_1_12) ? e : (... var_1_11 ? 100 : ...);

`property()` loads `var_1_17` on a path that knows `var_1_11 != 0` and that
the product test failed. The test inside the value loaded was rebuilt as
`var_1_4 * ite(c, var_1_12, 1) < var_1_12`: a second term for the test the
path's guard holds as `var_1_4 * ite(c, ite(var_1_11 = 0, 0, var_1_12), 1) <
var_1_12`. The guard does not settle the new term, so the solver had to prove
two 32-bit multipliers equal under `var_1_11 != 0`, which it does not finish.
ESBMC keeps one SSA symbol for `var_1_9` and has one test.

## Change

A load's value is walked with the path's bounds but without its Boolean facts
(`truth`; they stay out of data so that paths store the same terms). Such a
walk cannot tell a test the path's guards hold from any other. In
`Terms::assumed`, on a walk without `truth`, a comparison or overflow test
that `decide` does not settle is still rebuilt over its operands as the path
sees them, but the result is used only when it is true or false; otherwise
the comparison stays the term it was. `ite` arms, `select`s past stores and
arithmetic still take the path's view, so a load still folds to the side the
facts pick. A walk with `truth` (a branch or check condition) is unchanged:
there a test the guards hold is settled before its operands are looked at,
and `boolean_facts` requires that a select's index inside a condition folds
(#928). Soundness needs no argument: the walk's result has to equal the term
on the path, and the term does. The rule is the one already there for guards
that are connectives, which keep their node so that phi ites stay shared with
the path guards.

A first version kept every unsettled comparison, with `truth` or without.
It failed `boolean_facts`.

## Results

All 72 tasks, 60 s, 6 GB, one or two runs at a time. Base: no answer (20 run
here, 72 in CI). With the change 33 are proved, each by k-induction at bound 1,
in 0.9 to 13.7 s of wall time (median 1.8 s), and 39 still get no answer. No
verdict contradicts a `.yml`. The 33 are every task of the `file-76` (16),
`file-8` (14) and `file-66` (3) programs outside the wrapper variants.

Not adopted, measured together with the wrapper fold below: not walking
non-pointer loads under the facts at all answers the same 57 tasks, but gives
up every fold of a load's value.

`esbmc/32_floppy` dumps the same formulas at bounds 1 to 8 before and after,
and `esbmc-unix2/27_exStbFb` takes the same time (5.3 s).

## What is left

Of the 72, 24 wrapper tasks need another fold as well: a pointer loaded
through `phi ptr [@pa], [@pb]` has the offset `ite(c, base + 8, base + 12) -
base`, which `Terms::cancel` does not reduce to `ite(c, 8, 12)`, so the load
becomes `select`s at a symbolic index. With that fold and this change 57 of
the 72 are proved. Nine `functionizing` tasks stop on float arithmetic built
two ways (`fp.sub(x, c)` in `step()`, `fp.add(x, -c)` in `property()`), and
six wrapper tasks stop in the inductive step.

Tests: `load_shared_product` (no answer in 30 s before, 0.05 s after) and
`load_shared_product_false`; both ran natively under ASan and UBSan, the safe
one over 40 million random inputs without a report, the false one to its
assertion. The vereda suite passes (3,932 tests in six parts,
none failed, the five skipped are KNOWNBUG as before), and so do the imported
esbmc-floats (119), esbmc-cstd (151), esbmc-unix2 (183), esbmc-llvm (48) and
esbmc-k-induction (301 of 302; `is_pointer_invariant_list`, KNOWNBUG, runs to
its time limit with the base binary too).

Follow-up issues: #1382 stays open for the wrapper fold, the functionizing
tasks and the six wrapper steps.
