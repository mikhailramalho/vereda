# SC admission and barrier tickets

A barrier arrival returns an internal 64-bit ticket even on ILP32. Its low
half is the position within the group and its high half is the generation.
An arrival completing a group resets the position and advances the generation.
A resume needs a completing arrival in that same generation before its clock.
The serial choice is shared within a generation. Destruction requires position
zero. The public pthread API and the sequential model are unchanged.

The existing positive signed 32-bit count check bounds the position increment.
Every completed generation requires at least one event and the ledger rejects
event counts at or above UINT32_MAX. Thus neither increment wraps on an
admitted schedule, and no initialized ticket can equal the all-ones sentinel.

The SC clock encoder gives each thread a disjoint range of slots even when
ranks tie. Thread-specific key liveness still checks creation and intervening
deletions. Extra cross-thread clock disequalities add nothing. A process exit
orders each distinct thread, clock and guard triple once. Overlapping condition
wait checks and same-generation serial agreement are symmetric.

Indexing uses object identity only to exclude distinct concrete objects.
Symbolic accesses keep all candidates. Synchronization fields retain their
byte ranges and raw addresses of reused allocations still get checked.
The walker proves each group of admission obligations by asking whether
their disjunction can hold. On SAT with full schedule coverage and partial
results enabled, bisecting finds the first failure in the original order.
The failure and all subsequent unique obligations must be excluded from a
counterexample schedule. UNKNOWN still stops admission.

Heap accesses keep separate queries with the same deduplication. Combining
their different allocation and release choices regressed sc_sequenced_reads
from 7.22 to 9.66 seconds. On sc_shared_local_alias_heap_safe at 64 bits the
combined query was still running after a minute. Separate heap queries took
0.42 seconds on both main and the final version.

## Measurements

Local LLVM 23 Release (-O1), 64-bit front end, three interleaved runs against
47bbd4a0c. Median internal seconds and median peak MB on a shared machine.

| Test | Main seconds | New seconds | Main MB | New MB |
| --- | ---: | ---: | ---: | ---: |
| thread_barrier_generations | 0.570 | 0.179 | 79 | 49 |
| sc_barrier_input_safe | 0.063 | 0.030 | 49 | 42 |
| sc_sequenced_reads | 5.744 | 6.320 | 176 | 171 |
| thread_handle_guarded_array | 3.185 | 3.199 | 131 | 143 |

The latter two controls show no speed gain. The new tests check serial
agreement for symbolic counts one and two and allow a different serial
thread in the next generation, on both ILP32 and LP64.

Follow-up issues: none.
