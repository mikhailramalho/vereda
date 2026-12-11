# Keep checked-lasso promises out of late overflow settling

The late CVP/InstCombine overflow settling from #1461 runs after the checked
lasso graph's dead-edge cleanup. On the both-wrap-flags cycle it folds the
overflow guards to false and erases their abort calls, leaving dead bare
unreachable blocks. The recurrent audit correctly rejects those blocks, so
the auxiliary walk loses its FALSE answer.

The independent checked graph now skips that late settling block. Its overflow
intrinsics enforce input no-wrap promises rather than ordinary sanitizer
properties. Keeping the guarded operations preserves the repeated-state proof
without weakening its audit. Primary loads keep main's settling behavior for
every property. The repaired checked module matches the diagnostic module
obtained by disabling late settling; primary modules compare unchanged.

All 34 PR comparison invocations satisfy their expectations, restoring the
missing FALSE answer without changing the other verdicts. The focused lasso
and signed-ranking run passes all 187 tests. Four full vereda quarters each
pass 1,140 tests: zero failures, with seven skips in total.
