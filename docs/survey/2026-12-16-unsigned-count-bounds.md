# Unsigned count bounds for k-induction

On main at `621ec3fc4`, the four examples in #1931 all return UNKNOWN
through k = 16. The loop starts at zero, tests `i < n` in unsigned order
and increments i by one. The sum s starts at zero and advances by zero
or one. The induction step needs both `s <= i` and `i <= n`. At exit
the latter combines with the failed guard to give `i == n`.

The recurrence analysis already enumerates constant increments through
branches and selects. For a direct addition such as `s + (i & 1)`, it
now also asks ScalarEvolution whether the unsigned maximum of the added
operand is one. This supplies the possible increments zero and one.
The extra recurrence pass proposes the two unsigned bounds together,
sharing the bound on i across counters.

Testing the sign of a wrapping w-bit difference can reverse unsigned
order. For example, zero minus UINT_MAX is one at the original width.
Zero-extending both operands before subtraction puts every possible
difference in the signed range of w+1 bits. We use the next standard
width through 64 bits for source invariant rendering, then one extra
bit for wider arithmetic. The original program still runs at its original
width. The walker checks each proposal on entry and for preservation.

## Validation

The bit, branch, while and two-count tests now prove at k = 1 and run
as CORE. In the two-count test the existing equality between t and i
supplies the last link to the assertion. The false twin still fails.
A native test checks zero, equality at UINT64_MAX and the reversed
endpoints for both widened bounds with a reversed exit condition.

A separate 64-bit C variant proved at k = 1. Changing the increment to
`i & 3` gave a counterexample with n = 7 and s = 9. Starting s at one
instead gave a counterexample at n = 0.
