# Memory::candidates does not show in the walk (#1242)

Recorded 2026-12-09.

Issue #1242 listed seven costs around `Memory::candidates`, traced in the code
but not measured: no cache, a budget of 256 provenance arrays that ends in
"every exposed object", two calls in `copyArray` before its size test, no
`provBelow` step, a whole-map scan in `loopScalarObjects`, a `DenseMap` insert
in `nonNull`, and copies in `untracked`. This entry measures them. None shows,
so no code changed.

## How it was measured

A temporary build counted the calls to `candidates`, the calls with a pointer
term seen before, the time inside (two `steady_clock` reads per call), the
objects returned, the calls that ended in the exposed-object fallback and the
provenance arrays walked. The driver leaves through `_Exit`, so the counters
were printed just before it. An environment variable set the array budget.
Flat `perf record` profiles gave the self time of the other functions; the
build has no frame pointers and DWARF unwinding gave no usable call chains.
All runs were pinned to three cores of a loaded machine, so read the shares
and ratios, not the seconds.

## The probe of the issue

`struct node *t[N]` filled with N mallocs, then M times `t[i]->v++` at a
nondet index, `--unwind 1000 --dump-smt-only`.

| N | M | wall | candidates calls | repeated term | time inside | fallbacks |
|---|---|------|------------------|---------------|-------------|-----------|
| 200 | 0 | 0.8 s | | | | |
| 400 | 0 | 2.1 s | | | | |
| 800 | 0 | 7.6 s | | | | |
| 200 | 32 | 3.2 s | 2,872 | 2,280 | 57 ms | 544 |
| 400 | 32 | 7.5 s | 5,072 | 4,080 | 115 ms | 544 |
| 200 | 128 | 11.5 s | | | | |
| 400 | 128 | 23.1 s | | | | |

`candidates` takes 1.5 to 1.8 percent of the run. About four calls in five
repeat a term, so a perfect cache would save at most that share. The probe is
slow for other reasons: filling the table grows 2.6 to 3.7 times per doubling
of N with no access at all, and each access costs time linear in N (about
0.085 s at 200, 0.16 s at 400, 0.34 s at 800). The flat profile of N = 800
puts the time in `Terms::make` (12 percent), `Terms::node` (8 percent),
`guardStrides` (5 percent) and Bitwuzla's node table (4 percent);
`candidates` has 0.06 percent self time there.

## The whole Vereda suite

Over the 5,005 verifier runs of `ctest -L vereda`, `candidates` was called
5.4 million times, 4.4 million of them with a repeated term, and took 1.1 s
of 613 s of CPU, 0.18 percent. The largest shares are 5 to 8 percent, in
`struct_fields_stride_tables_*`, `mem_store_two_objects` and
`mem_store_chain_reads`. Every call in those returns one object after walking
no array, in about 200 ns including the two clock reads, so a map lookup and
a vector copy would cost as much as the walk it replaces. The fallback was
taken 229 times in the whole suite.

## The other items

The budget: with the budget lifted on the probe, the fallback goes from 544
calls to none, and `candidates` itself gets 20 times slower (57 ms to 1,144
ms at N = 200, 2.3 million arrays walked instead of 140,000). The exact walk
returns more objects, not fewer (112,216 against 95,544), since it follows
every store of the shared provenance array whatever its index. A second
probe put four pointers after a 300-byte buffer flushed by a write at a
nondet offset, beside K unrelated heap objects: the exact walk returned 3 to
6 percent fewer objects than the fallback (177,640 against 189,441 at K =
200, M = 64) and took longer (169 ms against 138 ms, in a 5.9 s walk). The
precision the fallback loses is lost by the index-blind walk as well, so
changing how the budget counts would buy nothing here. Three programs that
write through one table entry and read through another (N = 200) gave
VERIFICATION FAILED, as they must, with and without the budget.

`copyArray`: 64 copies of a 24-byte struct between entries of a 200-entry
table at nondet indices made 6,296 calls to `candidates`, 128 of them the two
before the size test; all of `candidates` was 0.5 s of a 15.4 s walk, 0.46
percent self time in the flat profile, and `copyArray` had no samples.

`provBelow`: a 40-pointer table copied by `memcpy` with a symbolic length,
then read 16 or 64 times beside 50 to 400 unrelated heap objects, never took
the fallback (every call returned one object without walking an array), so
this probe does not reach the case the issue describes. No probe was found
that does.

`loopScalarObjects`: an inner loop replaced by its transition (#1172) that
writes through a pointer root, after 500, 2,000 and 8,000 stores of
constants to a global array, showed no sample in `loopScalarObjects`; total
times were 0.1 s, 0.2 s and 0.7 s.

`nonNull` had at most 0.6 percent self time in any profile, and 0.01 to 0.02
percent on the table and copy probes. `untracked` had no sample on the table
probe under `--memory-leak-check`.

## Decision

No change. A cache keyed by the pointer term would need the term kept alive
and would have to be cleared whenever `fromInteger` gains an entry (it decides
what a call without integers skips), and the exposed-object fallback would
still have to be computed at each call, since it reads `objects`, which
`allocate`, `rollbackObjects` and the checkpoints of incremental BMC change.
That is risk of a missed invalidation for a saving of under 2 percent on the
probe built to show it and 0.2 percent over the suite.

Follow-up issues: the table probe's real costs are not in `candidates` and
are not tracked by #1242: filling `struct node *t[N]` with mallocs grows 2.6
to 3.7 times per doubling of N (check against #1223 before filing), and each
`t[i]->v++` at a nondet index costs time and memory linear in N (about 6 MB
per access at N = 200), in `Terms::make`, `Terms::node` and `guardStrides`.
