# Product ranges after unsigned narrowing

Unsigned multiplication narrowing from #851 hides a product's numeric
range behind a zero-extension. The unsigned range builder handled only
products with a constant operand, so two varying operands lost their
tighter bounds. In recursified_ps3, this leaves two unnecessary signed
subtraction-overflow checks at bound 513 and prevents reaching the real
overflow within the limit.

Keep narrowing and compute conservative product bounds using the existing
unsigned 128-bit arithmetic. The range constructor rejects endpoints that
exceed the target width; nonconstant products use stride one. Regression
tests cover bounds, wrapping, strides and separation of path-local facts.

| Benchmark | Before | After |
|---|---|---|
| recursified_ps3 | Timeout | FALSE_OVERFLOW at bound 1025 |
| recursified_ps4 | Timeout | FALSE_OVERFLOW at bound 217 |

These runs used the busy main machine, not the benchmark box. The verdict
changes stand; local timing ratios are not performance evidence. The own
suite and active imported tests pass, and the additional comparison cases
retain their verdicts.

The slowdown was reported in [Actions run 47447603301][run].

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301

Follow-up issues: #725 covers remaining signed and width work.
