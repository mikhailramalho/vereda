# Review the remaining core performance costs

This audit uses main at ebbd4b6d, LLVM 23.1.6 and camada 0.27.
Builds and local tests use CPUs 20-39 and 60-79. Individual timing pairs
use one CPU and alternate execution order. The local measurements below
are diagnostic comparisons on a shared machine.

## Constant interning and array reads

A cycles profile of vereda/mem_store_chain_reads places 8.46% of samples
in LLVM's xxh3 hash, 7.82% in the APInt constant table lookup, 7.64% in
Terms::read, and 5.29% in APInt key equality. These are self samples,
from 835 samples total. They identify work, without establishing that
removing that work will save the corresponding fraction of runtime.

A custom hash for constants up to 128 bits gave median walk times of
7.984 and 7.803 seconds across three alternating pairs. All runs returned
SUCCESSFUL. Peak memory remained approximately 1.19 GB.

A second experiment retained the existing hash for other constants and
interned 8-bit constants directly in 256 slots. This avoids hashing
repeated byte values. The three walk-time pairs were:

| Pair | Main seconds | Byte table seconds |
| --- | ---: | ---: |
| 1 | 8.442 | 8.372 |
| 2 | 8.556 | 8.408 |
| 3 | 8.563 | 8.691 |

All verdicts remained SUCCESSFUL, with approximately 1.19 GB peak memory.
The byte table's direction changed in the third pair. Neither prototype
establishes a sufficiently substantial gain to adopt here.

Terms::read already caches constant-store parent entry indices, and
constant values are held directly by their Term references. Avoiding
the APInt table lookup cannot remove the array-store traversal itself.

## Heap reachability

Memory::untracked introduces reachability symbols and ranks to prevent
unrooted cycles from retaining themselves. An experimental topological
encoding handled structurally acyclic candidate graphs directly and kept
the existing encoding for cyclic graphs.

At unwind 5, eleven benchmark formulas had nonempty acyclic graphs.
Three paired repeats of two candidates and two cyclic controls gave:

| Task | Main median s | Prototype median s |
| --- | ---: | ---: |
| ldv-memsafety/memleaks_test18 | 7.53 | 7.38 |
| ldv-memsafety/memleaks_test18_2 | 6.49 | 6.84 |
| memsafety/lockfree-3.1 | 4.92 | 4.85 |
| ldv-memsafety/memleaks_test12-2 | 18.17 | 19.60 |

Every verdict matched. The two target cases moved in opposite directions.
Issue #818 was closed after recording the results.

## Solver, walker and loop analysis

The existing solver groups identical violation terms before querying
them, separates assertion and unwind phases, and balances disjunctions.
The 33_s3_srvr_blast_04 screen spent less than one second walking at
each measured bound; its long phases were solver calls. This does not
provide evidence for a walker optimization on that fixture.

The previous experiment retaining walker-derived infeasibility lemmas
in the solver took 133.02 seconds on 33_s3_srvr_blast_04 against 130.41
seconds without those additional lemmas. It gives no reason to adopt
that change.

Loop analysis caches both matched and rejected loop summaries, and
callee eligibility is memoized by function and read permission. The
audit found no repeated whole-loop scan to remove in those interfaces.

## Floating-point encoding

Encoder's frem correction builds both r - abs(y) and r + abs(y), then
selects a result. Selecting the signed second operand first shares one
floating-point addition. The focused prototype improved all eight
measured configurations. The sign-failure fixture fell from 39.22 to
25.28 seconds solving. Full validation is tracked in #817.

The difftime model also creates avoidable floating-point work by
converting both timestamps before subtracting. Its exact integer
difference experiment and rounding validation are tracked in #813.

Deep binary chain compilation is excluded from this audit at the user's
request because its cost is a Clang issue.

## Walk-time solver work in 32_floppy

A separate cycles profile ran the C fixture with default checks and
--dump-smt-only. The walk completed in 62.862 seconds with 303 checks,
321 symbols and 930 MB peak memory. The 70-second timeout interrupted
the following SMT dump. This partial-process profile therefore includes
walking and some output, with no final verification solve.

Of 6,907 samples, 19.81% were in SAT propagation, 7.48% in clause
resolution and 6.69% in elimination ordering. Substantial solver work
occurs during the walk itself. The next investigation should attribute
those queries before changing state merging. Issue #827 tracks it.

The older error-label configuration had only four checks and a
39.238-second walk. Its total cannot be compared directly with this
default-check run.

Follow-up issues: #813, #817, #827.
