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
both widths and both flag/property-file modes.

A matched local O2 screen used both run orders on the same cores, under
fully concurrent SMT load. Per-bound median SOLVE seconds were:

| Bound | Main | Fix |
|---|---|---|
| 3 | 0.168 | 0.002 |
| 5 | 0.549 | 0.003 |
| 7 | 0.223 | 0.003 |
| 9 | 0.495 | 19.332 |

WALK was essentially unchanged, about 0.003-0.015 s per bound. The bound-9
regression repeats in both orders. No common completed prefix meets the
existing growth-fit sample/span rules. Capped totals are not compared.
All 18 historical controls complete with matching verdicts; one local
CPU increase is 15.1%, under changing background load.

At bounds 3-7 the fix removes the multiplication-overflow query. At 9 it
returns, and the standalone union SMT matches main byte for byte. This
union is not a trace of individual solver assumptions. Dumping also adds
terms and a push/assert/pop scope, so its timings cannot isolate backend
history. The later regression remains unresolved: keep the PR on hold.
Correctness validation finishes with 2257 own passes and four existing
skips, plus 29 active imported passes. No wrong verdict was observed.
The fix remains draft because its later-step performance regresses.

Follow-up issues: #969 retains the broader solver-growth investigation.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
