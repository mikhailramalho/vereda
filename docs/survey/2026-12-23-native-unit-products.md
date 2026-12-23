# Retain native multiplication by unit factors

On main 09aa64c87 the proposed floating-point changes increased
esbmc/github_302 from 4.44 to 25.53 seconds in a local Release build.
The sole SMT difference was a multiplication by one becoming a branch
on whether its input was NaN. Disabling this rewrite for multiplication
alone restored the original formula, with class and cast folds enabled.

Keep the native operation for unit products, including products obtained
by taking an exact reciprocal of a constant divisor. This preserves the
arithmetic NaN semantics and avoids adding a branch. In three alternating
pairs the median verifier times were 4.431 seconds on main and 4.337 seconds
after the fix. Both peaked at a median 258 MB, emitted identical SMT and
found the same failing assertion. The directed rounding test passed in
both native and bit-vector modes.

Follow-up issues: none.
