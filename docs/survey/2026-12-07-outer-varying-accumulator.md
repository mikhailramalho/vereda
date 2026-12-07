# Outer-varying accumulators in count-only loop nests (#530)

#510 composes an outer accumulator through a completed inner loop only when
the per-iteration delta is invariant in the outer loop, so a triangular nest
(`for i < n: for j < i: ++s`) was still unwound.

`Loops::match` (`src/analysis/loops.cpp`) now also accepts a delta that is
an affine recurrence `{a,+,b}` of the same outer loop with invariant `a` and
`b`, and builds the quadratic recurrence `{init,+,a,+,b}` with no wrap
flags. The walker's `evaluate` gives it the value `init + a·n + b·C(n,2)`
modulo 2^w. C(n,2) mod 2^w depends on n mod 2^(w+1), so n is kept to w+1
bits, the even factor of n·(n−1) is halved first, and the product is
truncated to w bits; zero and one iterations give zero. An exhaustive check
for widths 2 to 10 matched exact C(n,2). Higher degrees, quadratic pointer
recurrences and the coupled-state example of #530
(`summary_count_accumulator_coupled.c`) still fall back to unwinding.

The existing varying test becomes positive coverage; 13 new tests add false
counterparts and descending, zero-iteration, 32-bit wrapping, 8-bit, `unsigned
long` and branch-scoped cases at both widths, all run under ASan and UBSan
natively too.

## Measurements

The nested-loop SV-COMP tasks with outer-dependent inner bounds
(loop-acceleration/nested_1-*, loop-invgen/nested6 and nested9, loops/lu.cmp
and ludcmp, nla-digbench/egcd2 and cohendiv) and four imported loop-summary
tests keep their verdicts and times: their checks, memory effects or
nonlinear state keep them outside count-only summaries. No SV-COMP gain.
