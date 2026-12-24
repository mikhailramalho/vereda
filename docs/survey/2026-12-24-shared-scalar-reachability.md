# Share the scalar reachability state

Each input, return and continuation used to hold a full vector of ranges.
Even looking up an existing input copied the vector. A program with many
private globals and many helpers retained a copy at every helper, although
a call could affect just one entry.

Use the persistent array already used by interval analysis. Identical
subtrees have identical ranges, so joining them cannot grow the state.
Each differing leaf uses the same join function and widening count as
before. Only one growing join is counted for the whole point. The work
queue and the final visit of every reached point are unchanged.

One overlay operation handles both call directions. On entry, take the
transitive uses from the caller and leave every other scalar at full range.
On return, take transitive writes from the joined return state and every
other scalar from the continuation. Either side can be shared. Choosing
the larger side minimizes array updates without dropping any bits of
either mask.

## Measurements

Compared release builds at 478a2d3f0 with LLVM 23. Medians of three serial
pairs using --property unreach-call --incremental-bmc --max-k-step 1.
Seconds are Vereda internal time including IR preparation. Peak KiB are
from /usr/bin/time for the complete frontend invocation.

| Input | Before s | After s | Before KiB | After KiB |
| --- | ---: | ---: | ---: | ---: |
| 256 helpers | 0.089 | 0.050 | 48524 | 48524 |
| 512 helpers | 0.224 | 0.073 | 81916 | 50416 |
| 1024 helpers | 0.815 | 0.165 | 231440 | 53872 |
| 2048 helpers | 2.790 | 0.331 | 808840 | 62020 |
| ldv-linux-4.2-rc1 e1000e 43_2a | 3.229 | 1.758 | 398168 | 113360 |
| ldv-challenges i40e alloc-spinlock | 0.986 | 0.844 | 110616 | 110552 |
| ldv-linux-3.14 tg3 clk1 | 0.908 | 0.997 | 102368 | 103068 |

For the ILP32 scaling probe, generate N int globals and N noinline helpers.
Each helper assigns its own global __VERIFIER_nondet_int() & 7. Main calls
all helpers then checks every global against 7, calling reach_error if
greater. All runs proved TRUE. The 2048-helper wall time fell from 3.5 s
to 1.0 s.

The LP64 drivers were the three largest baseline peak-memory consumers
among the scalar proofs in the sample below. The slower tg3 median
included 0.861 s of IR preparation after the change versus 0.732 s
before. Median time after preparation fell from 0.154 s to 0.136 s.

## Differential checks

From each non-todo ldv-* directory in SV-Benchmarks, sort unreach-call
tasks by input size within each expected verdict. Take the middle input
of each group and the 90th percentile of the TRUE group if it has more
than two inputs. Use the task data model and a 12-second measurement
limit. All 48 outcomes and scalar proof decisions agreed, including 15
scalar proofs and 12 timeouts on both builds.

All 156 focused reachability, callback, induction and witness runs had
the same verdict. Ten correctness witnesses at both widths matched after
removing UUIDs and timestamps. A separate 65-global test alternated
integer widths and called a nested helper writing the first 0, 1, 2, 31,
32, 33, 34, 63, 64 or 65 globals. All 40 combinations of write set,
width and safe or failing final check agreed. The new regressions cover
both untouched caller values and a later widening of a nested return.

Follow-up issues: none
