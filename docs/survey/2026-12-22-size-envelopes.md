# Memory size envelopes and object lifetimes

Bounds and readability can use a representative constant size when the
offset range fits even the smallest candidate or misses even the largest.
Otherwise retain the previous size selection and existence guards.

For heap and stack lifetimes, remove candidates whose concrete dead flag
folds to false. Factor a shared dead predicate from the surviving set.
Keep the original stack identities for diagnostics and fall back to a
symbolic array read when predicates differ.

A direct Release probe against 76baac707 used a symbolic choice among
97 heap objects of sizes 8 through 104. The median time across three
pairs for 2,000 four-byte readability and bounds checks fell from 311
to 11.4 ms. This measures term construction. No isolated speedup is
claimed for the lifetime rewrite.

Of 192 focused C fixtures, 191 passed and one skipped. Direct solver
checks exercised heterogeneous sizes, free and lifetime restart at both
pointer widths.

Follow-up issues: none.
