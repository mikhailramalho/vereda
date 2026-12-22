# Index race candidates by byte offset

The object index still visits every earlier write to a large array.
A symbolic choice of arrays can force a scan of every earlier object.
On two disjoint streams of 4096 byte writes, sampling cycles on
835a38369 showed repeated extraction, hashing and equality checks.
The symbolic version spent 11.08 of 14.90 seconds in the walk.

Cache the offset alongside the object and start clock. Divide the
offset space into power-of-two cells at least as wide as the widest
access. Each nonempty access with a constant offset touches at most
two cells, identified by its first and last bytes modulo the pointer
width. This includes an access spanning the last cell and cell zero.
If a cell covers the entire offset space the index cannot exclude
anything. Empty accesses and symbolic offsets stay in a fallback list.

Index only completed runs of events from one thread. Choose the smaller
candidate count from the object and offset indexes, including each
index's fallback list. With no saving, scan the previous runs directly.
Merge lists in event order, consuming both copies of a crossing access
together. Remaining pairs use the same exact modular overlap, alias,
lock, thread, atomic and guard checks. The index needs linear space.
Both indexes can still give quadratic work, for example on repeated
accesses to a single byte or with symbolic objects and offsets together.

## Paired runs

Release build with LLVM 23.1.6, 835a38369 / indexed. Each row gives
medians of three alternating pairs. Wall includes the compiler and
solver. Instructions are user-space billions from perf stat. The host
was shared and wall times varied.

Use two global volatile unsigned char arrays of 128 bytes. Start one
worker and join after main's stores. Each thread runs R iterations,
each containing 64 straight-line stores of the iteration number to
consecutive bytes. The worker starts at 0 and main starts at 64, or
63 for the racing case. Both use the same first array in the fixed
case. In the symbolic case, each chooses its array independently once
using a nondeterministic conditional. Run with `-m64 --ub-data-race-check`
and `--unwind` R+1. At R=64 the disjoint tests exclude all 16777216
cross-thread write pairs. With one shared byte at R=32, 1024 pairs remain.

| Array, R | Wall s | Walk s | Instructions | Peak MB |
| --- | ---: | ---: | ---: | ---: |
| Fixed 16 | 1.65 / 1.47 | 0.37 / 0.17 | 2.68 / 2.01 | 109 / 110 |
| Fixed 32 | 3.98 / 3.05 | 1.31 / 0.38 | 6.53 / 3.84 | 180 / 180 |
| Fixed 64 | 7.50 / 5.11 | 3.65 / 0.54 | 18.34 / 7.64 | 329 / 327 |
| Symbolic 16 | 2.47 / 1.50 | 0.94 / 0.21 | 5.51 / 2.13 | 111 / 112 |
| Symbolic 32 | 7.67 / 3.14 | 4.95 / 0.52 | 17.55 / 4.07 | 180 / 180 |
| Symbolic 64 | 15.82 / 4.13 | 12.88 / 0.69 | 62.38 / 8.09 | 336 / 336 |
| Fixed 32 racing | 14.77 / 17.63 | 0.85 / 0.17 | 34.24 / 31.56 | 367 / 367 |
| Symbolic 32 racing | 10.92 / 7.74 | 2.73 / 0.25 | 36.13 / 22.55 | 339 / 339 |

The fixed racing case was slower end to end in this batch despite
less walk time and fewer instructions. The baseline wall times ranged
from 13.55 to 20.76 seconds and the indexed times from 10.07 to 17.73.
Repeating three alternating pairs on CPU 28 gave median wall times of
13.54 / 10.62 seconds and walk times of 0.64 / 0.16 seconds.
Most of this case runs in the solver.

All disjoint cases succeeded and both racing cases failed. Reports
including counterexamples matched after excluding version, progress and
timing information. The same comparison passed for 16 generated
multi-property programs with guarded and unaligned 2-, 4- and 8-byte
stores, mixed symbolic and fixed offsets and array choices, alternating
between 32 and 64 bits. A separate 400000-case randomized modular
arithmetic check included wrapping ranges and widths up to UINT64_MAX.
None of the 51924 excluded pairs overlapped.

## SV-Benchmarks controls

Two pairs per task via vereda-wrapper.py with the no-data-race property
and `-m32 --incremental-bmc --k-induction`. Both binaries matched the
YAML verdicts. Instruction counts changed by less than 0.1% on each.
These controls show no measurable general improvement on the suite.

| Task | Verdict | Wall s pair 1 | Wall s pair 2 | Peak MB pair 1 | Peak MB pair 2 |
| --- | --- | ---: | ---: | ---: | ---: |
| goblint-regression/09-regions_04-list2_nr.c | TRUE | 7.79 / 6.96 | 5.00 / 5.30 | 178 / 181 | 180 / 180 |
| goblint-regression/09-regions_03-list2_rc.c | FALSE_DATARACE | 6.57 / 6.37 | 4.66 / 4.65 | 169 / 171 | 171 / 170 |
| pthread-race-challenges/per-thread-index-inc-race.i | FALSE_DATARACE | 4.21 / 4.71 | 3.47 / 3.42 | 96 / 97 | 97 / 98 |
| pthread-race-challenges/per-thread-array-join-counter-race.i | FALSE_DATARACE | 18.81 / 17.68 | 14.47 / 14.91 | 238 / 245 | 248 / 248 |

The 725 Vereda CTest cases matching `^vereda/.*(race|sc_)` excluding
`sc_native` passed. The new crossing-store regression checks that both
halves can race and that a symbolic offset appears in order with no
duplicate report.

Follow-up issues: none
