# Skip stable memory work at checkpoints and exits

I compared release builds at 76baac707 and this patch on a synthetic
64-bit state with 5,000 stack allocations. Each stack object had a separate
provenance array containing one pointer to the same heap object. Times are
medians of three interleaved pairs on a shared machine, in milliseconds.
They isolate memory bookkeeping and do not predict whole-program gains.

| Operation | Main | Changed |
| --- | ---: | ---: |
| Ten leak graph builds without active locals | 590 | 9.75 |
| 5,000 size reads from a symbolic table after full publication | 877 | 149 |
| 5,000 unchanged layout checkpoints and rollbacks | 324 | 1.32 |

Current stack roots determine which separate arrays need summaries at exit.
An array reachable through an earlier copy still contributes its edges.
A complete size table permits an early select once the selector cannot fold
to a uniform size. Address lookups still have to place private objects.

A checkpoint retains a shared journal of first placements and newly published
rows. Each rollback undoes its own suffix. The last outstanding mark releases
the journal. Free-order state still needs a snapshot because solver callbacks
can mutate it during a speculative step.

The 32-bit and 64-bit direct tests exercise nested rollback, object ID reuse,
and a copy from an inactive stack array into an active one. Of 556 focused
CTest cases, 554 passed and both leak_bytes_uintptr cases skipped.

Follow-up issues: none
