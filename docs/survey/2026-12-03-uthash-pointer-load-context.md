# Recover pointer identity under the load's path

Recorded 2026-12-03. Related issue: #758.

## Benchmark provenance

The full SV-COMP run 46948623690 used Vereda
`8c062ba8be2336a91ef7225d1c1816b0af9a7bc3`. Its report job
143983258063 records SV-Benchmarks
`f3feef51a07ffe7c6ef58f3da3b7fe041af4fd25`. The reported
`uthash-2.0.2/uthash_SFH_test9-2.i`, its YAML and the unreach-call
property are byte-identical at upstream main
`55691fcec091b80732d047a59aca1a37ac2453c8`. There is no change anywhere in
the uthash directory between those revisions. This is not a benchmark
correction since the competition tag. The input's SHA-256 is
`778ae56da35cd6f76543ff08bc620656616568b3c6e9da25e5ff1225725ede1c`.

## Profile and cause

The initial reproduction on main `b52b9a5b` used ILP32, unreach-call and
incremental bounds 1 and 3, with a 6 GiB address-space limit. Bound 3 walked
in 77.944 s, producing three checks and 13 symbols at 1,751 MiB. The run
reached a 240 CPU-second limit without completing its solve.

A user-space CPU profile, restricted to the walk, is dominated by Bitwuzla
and its SAT and array solvers. Temporary diagnostics identify three
symbolic-size queries in `Walk::single`, all proving bucket-expansion
paths infeasible. Thus the reported walk time is mostly solver work during
the walk, rather than C++ traversal of the macro-expanded IR.

Two missing simplifications make these paths expensive. A pointer saved
and reloaded has a null condition shaped as
`(!success || base == 0) && !success`. Direct Boolean absorption reduces
it to `!success`; without it, the memory context cannot recover the
malloc-success condition and initialization writes become choices of bytes.
Later pointer reloads also retain choices in their provenance and address
bits even when the current path determines their arms. This hides object
identity and introduces shared-array reads and address recovery into the
bucket counts and expansion sizes.

## Change and bounds

`Terms::land` implements `(a || b) && a = a` for either order of both
connectives, using direct child comparisons only. It does not scan a
connective spine or distribute expressions.

For a pointer load under a nontrivial memory context, `Memory::load`
recovers at most two leading provenance choices using `Memory::side`.
This covers the integer-provenance wrapper followed by the allocation
choice in the reproduction. The discarded arms and selected leaf must be
constants, with at most one object ID besides null and integer provenance.
Otherwise both provenance and address bits retain their original terms.
Only if provenance changes does it simplify the address bits, using exactly
the recovered guards and their complements, with a budget of 32 nodes.
Other path facts cannot reshape the address.
The implication checks use the existing bounded `Terms::entails`; an unknown
implication or exhausted traversal keeps the remaining expression. The
recovered pointer is then built by the existing load code, including
integer provenance and null handling.

The transformation is local to the load's path and changes no stored
cells, global constraints or facts. Provenance and address bits each remain
equal to their originals wherever the current context holds. Integer and
floating-point loads retain their existing behavior.

The initial, broader experiment simplified address bits on every pointer
load. Its twelve-test watchlist passed CI's regression thresholds, but
`32_floppy` took 89.64 s against 76.16 s despite a faster walk. Requiring
provenance to change still took 103.41 s against 87.05 s in another batch.
Following up to 32 leading provenance choices regressed it to 125.25 s
against 72.99 s. These broader rewrites were rejected. Following only one
choice lost the uthash improvement, so two choices are retained and byte
simplification is limited to their guards. Recovering two choices across
arbitrary object IDs still timed out on `32_floppy`; requiring at most one
object ID restores its original performance. No restriction on allocation
kind is needed.

## Bounded measurements

The comparison uses main `904dc09b`, this nullable-pointer change, LLVM 23.1.6,
camada 0.26 and mimalloc 3.7.0 in RelWithDebInfo builds. Both binaries read
the same compiler output. Runs use the CPU set 20-39,60-79, a 6 GiB
address-space limit and a 120 CPU-second limit. The sampled configurations
run concurrently, with at most 40 workers. The reported ILP32 test has
three runs per binary; the others have one. The LP64 configuration is an
additional check; the tasks' YAML files specify ILP32.

These measurements use incremental bounds 1 and 3 with `--dump-smt-only`:
they measure the walk, including its solver queries, and formula export,
not a completed verification. Main's baseline batch overlaps an unrelated
watchlist batch on the same permitted CPU set; the millisecond head runs
are not evidence about small percentage differences.

| Input | Model | Bound-3 walk before | After | Peak MiB before | After |
| --- | --- | ---: | ---: | ---: | ---: |
| `uthash_SFH_test9-2` | ILP32, median | 100.512 s | 0.004 s | 1,757 | 43 |
| `uthash_SFH_test9-2` | LP64 | CPU limit before completing walk | 0.007 s | 3,229 | 46 |
| `uthash_SFH_test1-1` | ILP32 | CPU limit before completing walk | 0.004 s | 1,787 | 42 |
| `uthash_JEN_nondet_test1-1` | ILP32 | CPU limit before completing walk | 0.004 s | 1,766 | 41 |
| `uthash_BER_test9-2` | ILP32 | 0.000 s | 0.000 s | 43 | 43 |
| `uthash_FNV_test9-2` | ILP32 | 0.000 s | 0.000 s | 43 | 42 |

The reported ILP32 task has one check and six symbols at bound 3, against
three checks and 13 symbols before. The extra expansion paths fold away;
the initial insertion loop still needs a larger bound.

## Watchlist

The twelve-test comparison uses the regression fixtures and flags from
main with both binaries. Each pair runs side by side, the pairs concurrently,
on the same allowed CPU set. The base wall limit is 120 s; the head limit
is the greater of 120 s and 1.5 times base wall time. These are single
paired samples, so small percentage differences are not established
regressions or improvements. Neither the time nor memory thresholds in
`tests/bench.py` flag a regression, and completed verdicts agree.

| Test | Wall s before | After | Verdict |
| --- | ---: | ---: | --- |
| `esbmc/32_floppy` | 85.38 | 85.89 | FAILED |
| `esbmc/github_10063_heap` | 19.41 | 19.90 | UNKNOWN |
| `esbmc-nonz3/33_s3_srvr_blast_04` | limit | limit | timeout |
| `esbmc-unix2/27_exStbFb` | limit | limit | timeout |
| `esbmc/11_cars` | 26.16 | 24.89 | SUCCESSFUL |
| `vereda/lib_expf_false` | 7.26 | 8.70 | FAILED |
| `vereda/lib_sinf_false` | 7.20 | 8.07 | FAILED |
| `vereda/lib_erff_false` | 5.55 | 5.58 | FAILED |
| `vereda/lib_sin_false` | 5.94 | 5.65 | FAILED |
| `vereda/lib_logf_false` | 3.03 | 3.97 | FAILED |
| `vereda/mem_store_chain_reads` | 9.89 | 11.53 | SUCCESSFUL |
| `esbmc/github_302` | 10.90 | 11.12 | FAILED |

`32_floppy` retains both its walk and solving behavior: 38.66 / 42.36 s
before, 38.82 / 42.70 s after, with 1,488 / 1,491 MiB peak memory.
An absorption-only ablation against the original `b52b9a5b` baseline also
keeps its timing, 86.79 / 85.60 s total. The rejected pointer rewrites,
rather than direct Boolean absorption, caused its large slowdown.

## Validation

The Boolean unit tests prove absorption against raw solver connectives in
all operand orders and with negated operands. Pointer-load unit tests
prove equality to the stored pointer under the context for 32- and 64-bit
pointers, offsets, null arms, nested choices, unrelated guards and a chain
longer than the provenance recovery budget. They also return to an unconditioned
snapshot, checking that path-local results do not leak, and check that an
unrelated known guard does not reshape a multi-object pointer join. Heap,
stack and static objects are covered.

The passing and failing C regressions reload an allocated bucket pointer
through a separate function. On main the passing test creates four
symbols; with the change it creates three because the impossible expansion
is pruned before allocating. Both tests run in ILP32 and LP64.

After merging main at `201636a3`, the final full Vereda suite has no
failures across 1,449 configurations (1,448 pass, one existing skip). The imported sample
`ctest --test-dir build -LE vereda -I 1,8000,7 -j40` has no failures across
934 configurations (443 pass, 491 skip). Both suites run on the allowed
CPU set with 40 workers. The bound-3 reproduction is rechecked after this merge at 0.004 s.
The final deep-chain unit test also passes after
making its alternative offsets distinct, preventing its choices from
collapsing into a single guard.

## Remaining scope

The small-bound walk improvement does not establish that all uthash tasks
finish. An unrestricted exploratory run of the broader candidate reached
bound 61, with a 0.388 s walk there, then exhausted its 120 CPU-second limit
before completing that bound's solve. Issue #758 remains open for the
remaining end-to-end cost and the wider uthash property set.

Follow-up issues: #758.
