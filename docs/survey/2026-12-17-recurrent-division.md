# Checked arithmetic in repeated states (#1982)

The nine expected-false elevator tasks all reached the same two audit
barriers. First, the input uses signed division by three. For a nonzero
constant divisor, excluding signed minus one rules out the only possible
division overflow for any dividend. Both audits reject exact division,
which could produce poison when the remainder is nonzero.

After that change alone, the checked walk still failed its prepared IR
audit. In elevator_spec13_product21.cil.c, LLVM merges two results at the
outer header of existInLiftCallsInDirection. The initial decrement can
overflow and keeps its checked intrinsic. On the back edge the inner loop
has already established a lower bound. LLVM folds the overflow flag to
false and inserts the decrement into a constant pair whose first field is
poison. That field is overwritten in full. Require the surviving field
to be a constant integer and the inserted integer to be a constant integer
or an audited SSA value. No input aggregate rules change.

The outer-header snapshot support from #1995 is needed here. When the
inner scan finishes at five, the decrement brings the outer index back
to four. The checked witness repeats the header at line 2663, including
the memory read by the step.

## Measurements

Release build with LLVM 23, ILP32, ten workers, 20 seconds per invocation
and `--property termination --incremental-bmc --k-induction --max-k-step 6`.
The comparison includes #1995 at d79cb5181 merged locally with 47e6c214d.

| Configuration | UNKNOWN | FALSE_TERMINATION |
|---|---:|---:|
| 47e6c214d | 9 | 0 |
| With #1995 | 9 | 0 |
| With #1995 and division | 9 | 0 |
| With #1995 and both changes | 0 | 9 |

All nine witnesses appeared at bound two. The other 85 elevator tasks
expect termination and returned TRUE both with #1995 alone and with both
changes added. The Vereda termination suite had 691 passes and 66 skips.
