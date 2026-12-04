# Use one floating-point adder to correct a remainder

LLVM `frem` rounds the quotient toward zero. The solver operation
`fp.rem` rounds the quotient to nearest, so the encoder corrects a
nonzero IEEE remainder whose sign differs from the dividend. For a
negative dividend it subtracts the divisor magnitude. For a positive
dividend it adds that magnitude.

Both branches used to build an adder. Selecting the signed magnitude
first leaves one addition in the bit-vector formula. In camada 0.27
bit-vector floating-point subtraction already adds the negated operand.
The correction predicate, rounding mode and unadjusted remainder are
identical, including the path that returns a signed zero.

## Measurements

On main at `ebbd4b6d` and the single-adder prototype, all eight focused
configurations retained their verdicts. The local screen invoked the C
fixtures directly, using each default configuration plus a second run of
`fmod_nondet` with `--fp2bv`. These local numbers use a different
configuration from the dedicated machine RUN-flag measurements below.
Their absolute times cannot be compared directly. Solve times in seconds:

| Test | Main | One adder |
| --- | ---: | ---: |
| ieee_rem_fmod_sign_fail | 39.22 | 25.28 |
| fmod_nondet | 24.50 | 14.27 |
| fmod_nondet with `--fp2bv` | 22.88 | 16.39 |
| fmod_values | 10.47 | 7.92 |
| ieee_rem_fmod_bound | 2.14 | 1.22 |
| ieee_rem_fmod_sign | 1.39 | 0.99 |
| fmod_double | 1.12 | 0.94 |
| fmod_false | 0.12 | 0.10 |

The dedicated benchmark machine compared the regression fixtures with
their own RUN flags. Wall time for `vereda/fmod_nondet` fell from 7.63
to 4.78 s and from 6.16 to 3.80 s with `--fp2bv`. All eight verdicts
matched. The sign-failure fixture already took 0.08 s on that baseline
and took 0.07 s with the change.

All 17 archived ReachSafety tasks gave the expected verdict in paired
200-second runs. Total CPU time was 675.04 s on main and 675.63 s with
the change. Every task was within 0.74% of its baseline. The eighteenth
case, `uthash_SFH_test9-2.i --unlimited-k-steps`, was SUCCESSFUL on both
builds. Swapping cores between runs gave wall times of 49.49 and 49.33 s
on main and 49.47 and 49.41 s with the change.
