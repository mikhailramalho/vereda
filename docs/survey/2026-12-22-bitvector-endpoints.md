# Fold single-value comparisons and bitvector arithmetic

Use an equality when only one input meets a comparison. A concatenated
constant high part decides the comparison on a mismatch. Matching prefixes
leave an unsigned comparison of the remaining bits. Use known zero bits
to reject impossible equality constants and known nonnegative values to
replace sign extension and arithmetic right shift. Negation wraps at the
original width. Unsigned division of zero by zero yields all ones and its
remainder is zero.

Checked against solver primitives at widths 1, 2, 7, 8, 32 and 65.
The 748 focused CTest entries had no failures, including 21 skips.
Three-run median verifier times in ms on d6bb3f0c3 and this branch
were 41 and 40 for funnel_shift, 13 and 12 for struct_fields_copy_return
and 24 and 24 for mem_provenance_select. The differences are too small
to establish a performance gain.

Follow-up issues: none
