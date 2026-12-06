# Reusing narrow's bounds inside given (#995)

`Terms::given(e, cond, holds)` narrows `cond` to bounds on its operands, then simplifies `e`
under them. The bounds depend only on `(cond, holds)` and the global bound table, not on `e`,
and `given` already cached an empty result in `noBounds`. Memory joins call `given` for every
merged cell under the same condition, so a non-empty result was recomputed again and again.

On SystemC that recomputation was cheap: narrow took under 6% of given's CPU time, and the
time went to the value-specific `assuming`. On the realloc tasks it was the other way round.
At k=63 narrow took 57% (array-realloc-2) and 70% (array-realloc-3) of given's CPU, 99% of
the calls came from `Memory::ite`, and over 99% repeated a `(cond, holds)` already seen in the
bound.

The non-empty bounds are now cached per `(cond, holds)` beside `noBounds`, and cleared in the
same places: when `Terms::bound` inserts a global bound and in `releaseWalkTables`. The
`assuming(e, known, 64)` call still runs for every value with the same budget. Measured on the
main machine against 2cb2818a, walk time fell from 13.5 to 6.0 s on array-realloc-2 at k=63,
from 193 to 70 s over its incremental schedule to k=65, from 4.9 to 1.6 s on array-realloc-3
at k=63, and from 299 to 104 s over its schedule to k=92. SystemC token_ring and pipeline,
ppp and krb5Fixed did not change beyond noise. Peak memory moved by under 1%, and all 167
base/candidate SMT dumps were byte-identical.
