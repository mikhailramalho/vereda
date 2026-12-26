# Compose writer domains across rows

This supersedes both concrete writer prefix experiments. The first
introduced a discontinuity between 256 and 257 columns. The second
projected storage growth to decide when to stop unrolling. Both could
leave a large collection of stores for a later symbolic read. At
4cf9b8b71 the review reported six lost proofs and a missed violation.

The ordinary walk now tries the existing joint domain for deterministic
nested writes. Each containing axis must reach its child exactly once
per full visit. A child executed before the exit test also runs on the
exiting visit. The innermost store keeps its actual path guard. The
outer loop still executes its final partial visit in the original CFG
with the transferred memory. Unproved alias separation, rectangularity
or address arithmetic leaves the original row summary available.

An exit switch may dispatch a constant selected by control flow. When
each arm of a dominating branch determines one destination on every
incoming edge, ScalarEvolution can count the visits from the original
branch condition. The joint domain also supplies a local proof that an
unsigned affine offset fits before extension. That proof contributes
no new global no-wrap flags.

## Measurements

Release, LLVM 23, 64-bit unreach-call, one local run per review case
with up to four simultaneous runs. Times are Vereda totals.

| Rows × columns | Expected and observed | Seconds |
|---|---|---:|
| 500 × 4 | TRUE | 0.018 |
| 50 × 64 | TRUE | 0.022 |
| 50 × 255 | TRUE | 0.347 |
| 50 × 256 | TRUE | 0.036 |
| 50 × 257 | TRUE | 0.350 |
| 50 × 600 | TRUE | 0.328 |
| 50 × 257 with a wrong expectation in row 7 | FALSE | 0.048 |
| 1000 × 4, symbolic read | TRUE | 0.017 |
| nest_in, 1000 × 4, fixed reads | TRUE | 0.008 |

A guarded do-while writer preserved a skipped column and row padding.
Changing the expected last value produced FALSE. An early break in
one row prevented joint composition and exposed an unwritten cell.
The in-place writer test still checks the target and witness input 42.
Summarised stores need no intermediate concrete assignment lines.

The ILP32 wrapper with incremental BMC and k-induction still proved
add-2-n-u, copy-partial-2-n-u, diff-2-n-u, copy-2-u and init-2-n-u at
bound one.

Follow-up issues: none.
