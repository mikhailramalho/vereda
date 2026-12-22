# Index bit-vector literals by their stored values

The walk keeps each literal in a deque so its address can identify the
term through solver replay. The previous DenseMap also kept a second
APInt, including a second allocation for wide words. A DenseSet of
pointers can compare the incoming value with the deque entry directly.
For one-word values the same mixer used by the expression table includes
both the width and bits. Wider values use LLVM's APInt hash. Every lookup
checks width and all bits for equality. A miss takes a second probe to
insert the newly allocated entry.

Values 0 through 255 at widths 1 through 64 use lazy per-width pointer
pages, bypassing hashing. Each used width adds 2 KiB on a 64-bit host.
A walk with few distinct constants can therefore spend more on pages
than it saves on the table. Releasing the walk drops both indices and
keeps the deque for saved terms.

## Measurements

Release builds on e858b2250 using LLVM 23.1.6. Each value is the mean of
two full frontend runs of the first RUN line pinned to CPU 35, including
compilation. The order was base, pages only, compact set only, both, set
only, pages only, base, both. The isolated variants shared the same class
layout with the unused index empty. Each cell gives billions of retired
user instructions and peak RSS in MiB.

| Case | Base | Pages only | Set only | Both |
| --- | ---: | ---: | ---: | ---: |
| mem_store_chain_reads | 28.73 / 1228 | 27.77 / 1210 | 28.09 / 1140 | 27.60 / 1141 |
| mem_store_two_objects | 20.99 / 998 | 20.22 / 998 | 20.45 / 925 | 20.04 / 920 |
| incremental_folded_retained_cap | 13.47 / 564 | 13.43 / 563 | 13.21 / 452 | 13.20 / 451 |

All three succeeded. Mean wall seconds went from 10.21 to 9.54,
7.66 to 7.54 and 3.78 to 3.89 respectively on a shared host with
concurrent builds and tests. The two negative controls order_fact_branch_false
and kinduction_points_to_caller_frame_false still failed as expected.
The latter took 3.88 to 4.40 seconds with a 0.005% instruction increase.

A scalar hash sanity check on 262,144 values of each form (consecutive,
repeated 32-bit halves, high half only) gave 5, 6 and 11 duplicate
32-bit hashes. The native regression exercises a collision, table growth,
mixed widths through 129 bits and materialization after index release.
Focused CTest passed 464 cases with four existing skips.

Follow-up issues: none
