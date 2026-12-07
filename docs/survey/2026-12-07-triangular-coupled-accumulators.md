# Coupled accumulators in nested count loops (#530)

PR #1038 integrates an outer-loop accumulator whose per-iteration delta is
already an affine recurrence `a + b*k`. It still unrolled the common
triangular case where the delta reads another header phi:

```c
for (i = 0; i < n; i++) {        // q += d each outer iteration
  for (j = 0; j < m; j++) s += q; // s's delta is m*q
  q += d;
}
```

`Loops::match` now resolves header phis to a fixed point: each pass
substitutes the recurrences already proved (`SCEVParameterRewriter`) into a
phi's delta and applies the same invariant/affine test as before. A pass
that proves nothing ends the loop, so it terminates; phis that depend on each
other in a cycle are never substituted and stay unrolled. With
`q(k) = q0 + d*k` the delta becomes affine and `s(k) = s0 + a*k + b*C(k,2)`
modulo 2^w, evaluated by #1038's existing code. No no-wrap flag is assumed.

Tests: increasing and decreasing (wrapping) `q`, two accumulators reading
`q`, `q` updated from the inner index, unsigned long wrap, each as a safe and
a false pair at `-m32` and `-m64`, a narrow `unsigned char` q that
wraps and is not summarised, plus a cyclic pair that keeps its
unwinding assertion. `summary_count_accumulator_coupled.c` now reaches its
assertion instead of an unwinding one. Every C example also ran natively
under ASan and UBSan.

On nested_1-1/1-2, nested6, nested9, lu.cmp, ludcmp, egcd2, cohendiv and the
imported array_loop_summary tests, no verdict and no time changed against
main or #1038: none of them has this shape.

Not handled: delta coefficients hidden in bitwise IR (`2*q + 1` becomes
`(q << 1) | 1`, a SCEVUnknown) and cubic recurrences, including an inner
trip count that varies with the outer loop.

Follow-up issues: #1075 (bitwise deltas), #1076 (cubic recurrences).
