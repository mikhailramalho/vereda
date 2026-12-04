# Preserve partial sums across integer choices

The SV-Benchmarks ILP32 task fermat1-ll_valuebound20 checks a quadratic
invariant after updates in two nested loops. The slowdown is in solving the
later bounds. Linear normalization (#742) collects repeated symbolic terms.
Across iterations this can turn a shared sum plus a repeated choice into
a new expression with a coefficient on the choice. For example, if
p = joined + x is also used elsewhere, rewriting p + joined as
2 * joined + x leaves the solver with both forms.

Retain the incoming expression when normalization would rebuild multiple
distinct products and one of their factors is a choice. This applies to conditional expressions as well as control-flow joins.
The entire sum is retained: choice + x + x can therefore keep both x terms.
Single-product coefficient folds still apply. This selects between equivalent bit-vector
expressions. A unit test checks that the shared operand survives and asks
Bitwuzla to refute a difference from the expanded form.

On main 780035a9 with only this change, full verification fell from 172.80 s
to 99.02 s, both TRUE. Bound 9 solving fell from 109.08 s to 57.34 s.
On the earlier 5408b408 base, the fixed-bound SMT dump shrank from 174,958
to 158,412 bytes. The historical cd080df7 run took 89.55 s.

## Cumulative watch list

The reference includes #804 and #805 on 5408b408. The candidate adds only
the Fermat change to that reference. Times are wall seconds on this machine
with LLVM 23.1.6, camada 0.27 and Bitwuzla 0.11.1. ReachSafety used the
f3feef51 inputs, task data models, unreach-call and a 200 s limit. Uthash
used the driver's default properties with unlimited k steps. All verdicts
matched, including VERIFICATION SUCCESSFUL on uthash.

| Task | Reference (s) | With change (s) |
| --- | ---: | ---: |
| Problem05_label40+token_ring.02.cil-1 | 123.64 | 122.54 |
| Problem05_label41+token_ring.01.cil-1 | 114.83 | 113.33 |
| Problem05_label44+token_ring.02.cil-1 | 115.53 | 114.53 |
| Problem05_label47+token_ring.01.cil-1 | 125.04 | 123.34 |
| gcd_1+newton_2_5 | 128.54 | 126.74 |
| gcd_1+newton_3_5 | 124.04 | 122.94 |
| gcd_2+newton_3_7 | 125.64 | 124.14 |
| coral-benchmark20 | 122.54 | 121.13 |
| hardness_kloop_100_1loop_file-46 | 1.81 | 1.81 |
| hardness_kloop_50_1loop_file-76 | 1.31 | 1.31 |
| btor2c-lazyMod.brp2.4.prop1-func-interl | 134.55 | 132.65 |
| log_5_unsafe.c-amalgamation | 129.84 | 128.44 |
| poly_8_8_8_thresh_3_unsafe.c-amalgamation | 126.24 | 124.74 |
| softmax_7_unsafe.c-amalgamation | 134.15 | 132.24 |
| cs_fib_longer-1 | 96.21 | 95.11 |
| hardness_kloop_100_1loop_file-172 | 9.12 | 9.02 |
| fermat1-ll_valuebound20 | 151.17 | 98.11 |
| uthash_SFH_test9-2 | 115.73 | 114.41 |
