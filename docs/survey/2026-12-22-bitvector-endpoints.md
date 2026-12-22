# Fold single-value comparisons and bitvector arithmetic

Use an equality when only one input meets a comparison. A concatenated
constant high part decides the comparison on a mismatch. Matching prefixes
leave an unsigned comparison of the remaining bits. Use known nonnegative values to
replace sign extension and arithmetic right shift. Negation wraps at the
original width. Unsigned division of zero by zero yields all ones and its
remainder is zero.

Checked against solver primitives at widths 1, 2, 7, 8, 32 and 65.
The 748 focused CTest entries had no failures, including 21 skips.
Three-run median verifier times in ms on d6bb3f0c3 and this branch
were 41 and 40 for funnel_shift, 13 and 12 for struct_fields_copy_return
and 24 and 24 for mem_provenance_select. The differences are too small
to establish a performance gain.

CI exposed two interactions. Replacing a product by negation before
regrouping broke constant product chains. Regroup first and recognize
negation as a factor of minus one. Separately, only disabling eager
equality rejection by known zero and high bits restored the expected
check counts on deref_garbage_argv and both widths of range_walk_budget_safe.
The verdicts stayed correct, but losing those folds left extra solver
work. The equality change is omitted. All four failures and eight
controls passed locally after these changes.

Follow-up issues: none
