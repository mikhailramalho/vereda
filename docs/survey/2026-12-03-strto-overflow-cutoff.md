# Compute the overflow cutoff once in the strtol models

The four integer string conversions share a digit loop. For a prefix `n`
and digit `d`, the old check tested `n > (limit - d) / base`. A symbolic
digit could therefore introduce another 64-bit division at every iteration.
The base and limit are fixed once the model has parsed the sign and prefix.

Write `limit = cutoff * base + lastDigit`, with `0 <= lastDigit < base`.
Multiplication by the base and addition of the digit exceed the limit exactly
when the prefix exceeds the cutoff, or equals the cutoff and the digit
exceeds the remainder. The model computes this without a potentially
overflowing product. It still consumes every valid digit after an overflow
so the caller's end pointer reaches the same character.

On the performance machine, paired with main at `ebbd4b6d`, the results
using the regression tests' own flags were:

| Test | Solve s, main / change | Wall s, main / change | Peak MiB, main / change |
| --- | ---: | ---: | ---: |
| vereda/lib_strtol | 1.63 / 0.91 | 1.70 / 0.98 | 175 / 130 |
| vereda/lib_strtol_range | 0.01 / 0.00 | 0.06 / 0.05 | 46 / 44 |
| vereda/lib_strtol_false | 0.01 / 0.01 | 0.07 / 0.06 | 45 / 46 |

The range fixture checks the largest signed and unsigned positive values,
the most negative signed value, and the errno and end-pointer results with
a symbolic final digit. All three fixtures kept their expected verdicts.

The 17 ReachSafety tasks used to track recent solver regressions all gave
the correct verdict with both builds. Under the 200 s CPU limit the paired
run took 676.07 s combined on main and 676.86 s with the change. Every task
stayed within 0.7% of its baseline. On the main machine the additional
uthash_SFH_test9-2.i run with `--unlimited-k-steps` took 98.87 / 100.75 s
CPU and reported SUCCESSFUL on both builds. None of these 18 inputs links
the integer conversion model in its prepared IR.
