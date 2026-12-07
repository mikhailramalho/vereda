# Summaries for the rest of a partly unrolled loop (#531, second item)

`Walk::loop` tried `summarise` only when a loop was entered at iteration 0.
Under incremental BMC an early bound cuts a loop, and the resumed bound
continues from a checkpoint at iteration `start`, so that loop was unrolled
to the end even when it fits a summary. In the matrix-product test the
eight column iterations needed bound 9 although a fresh walk at bound 4
summarises them.

A resumed loop now summarises its remaining iterations. The nondet index
`k` stays absolute, with `start <= k < trips`, so the header recurrences
and exit values are evaluated as before; the memory lambda starts at
`start * stride` past the first element and covers `trips - start` elements
(none when the loop already ended), numbering them from the suffix start.
The checkpoint's memory, checks and nondet values for iterations before
`start` stay as they are. The existing eligibility (non-overlapping affine
stores, no read of another iteration's element) means a suffix iteration
cannot read anything an unwalked earlier suffix iteration would change. A
resume point the trip count's width cannot represent leaves the loop
unrolled.

Six new tests (shared fixture `summary_suffix.h`) cover safe and false
suffix results, a violation in the walked prefix, one in the summarised
suffix, and a second resume after the summary, at both widths.
`summary_matrix_product_incremental.c` now proves its 16 outputs at bound 4.

## Measurements

The 165 unreach-call tasks of array-examples, array-industry-pattern,
array-programs and array-crafted, property-file defaults, 5 s, two runs per
binary in opposite orders: no verdict changed and CPU was equal (521.8 s on
both).
