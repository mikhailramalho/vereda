# Narrow promoted signed products

Two sign-extended symbolic factors fit in the sum of their source widths,
including the two most negative operands. Preserve the full-width product
where the walker requires a common abstraction. PR #2488 already handles
symbolic sign-extended divisors and remainders.

Against 76baac707, six alternating pairs of processes checked 300 independent
products of signed bytes promoted to 32 bits, each constrained to equal 13.
Median wall time including Bitwuzla fell from 1,344 to 586 ms. Retained
term records before solving increased from 2,701 to 5,101 because the
narrow encoding adds slices and extensions.

The direct folding test compared all inputs of several widths with native
multiplication. All 265 focused CTests passed after rebuilding and rerunning
float_choice_cmp.

Follow-up issues: none.
