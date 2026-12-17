# Overflow checks settled by operand ranges before the first branch

An overflow intrinsic reached before any branch fact runs `assuming()` on its
overflow bit, which skips its path walk when there are no facts. The operand
ranges alone can still rule the overflow out, as in `x * y - x` with `x` and `y`
sign-extended from `int` to `long long`. The encoder now asks `Terms::decide`
on the bit with no assumptions in that case and binds false when it is
refuted, so the check folds away before the solver.

This is the range part of #2007, split from its witness trial (setting every
input to the signed maximum), which stays a draft.

Results: `tests/vereda/widened_product_range.c` walks with 0 checks at both
widths and verifies; the overflow, range and solver-verdict tests (351) pass.
Alone, the change does not recover `recursified_geo3-ll2` (ILP32 no-overflow,
incremental BMC and k-induction): it still times out at 60 s, as on main. The
task gain of #2007 comes from its witness trial.

Follow-up issues: none
