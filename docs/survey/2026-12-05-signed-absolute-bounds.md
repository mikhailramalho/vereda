# Bounds through signed absolute value

The NoOverflows-Juliet solve-growth table from [the nightly run][run]
contains 40 socket-input square tests. All 40 retain their fitted growth
with corrected #980 parsing. The program checks `abs(x) < limit` before
squaring x, but the range folder knows bounds only for the absolute value.
The solver must prove the square safe through the decimal-input loop.

Propagate the absolute value's upper bound back to its operand for the
exact signed-abs select, only when the same path facts already exclude
INT_MIN. Wrapped abs(INT_MIN) is negative, so the exclusion is essential.
Intersect the old signed bounds and keep existing exclusions; infer
nothing from an absolute value's lower bound.

Focused validation passes, including exhaustive widths 2 through 8,
strict/non-strict square boundaries at 8, 32 and 64 bits, nonmatching
shapes, sequential facts and a satisfiable unsafe INT_MIN case.
The positive regression requires zero checks: it fails on the PR base in
both widths and both flag/property-file modes. Matching per-bound WALK and
SOLVE measurements and remaining own/import checks are pending.
No performance result is claimed from the busy development host.

Follow-up issues: #969 retains the broader solver-growth investigation.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
