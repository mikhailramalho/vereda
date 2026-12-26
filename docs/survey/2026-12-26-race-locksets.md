# Converged protection at shared accesses

The static race proof used to append accesses every time a basic block
lost a lock at a join. Those earlier records cannot help because the final
set is the intersection. A first pass now solves the lock and atomic-depth
transfer for each calling context. A second pass walks its reachable blocks
once and records accesses, including those of helpers called with the
converged protection. The active-call check still refuses recursion.

An exact global mutex and byte offset get a stable bit in a growable
SmallBitVector. Removing high bits trims the key so equivalent protections
can share cached contexts. A release without ownership, or through an
ambiguous address, still disqualifies that lock. The proof removes
disqualified bits before comparing accesses.

The linked byte-copy and fill routines touch a destination and, for copies,
a source. The proof records both using the existing range checks. A symbolic
length covers the whole target, and an ordinary program definition still
gets analyzed through its body. Numeric worker results may flow back to the
thread creation edge in this proof because it refuses every join with a
result slot. The walker keeps the stricter numeric pointer flow check.

Decimal suffixes from LLVM linking preserve synchronization type identity.
A renamed C11 mutex still needs initialization. The protocol proof requires
C11 lifecycle tracking before accepting a C11 type as a whole mutex.

## Measurements

Local LLVM 23 Release builds, median of three verifier runs per data model
under no-data-race. Baseline was #2771 at 9af4f73d7. Times in milliseconds
include IR preparation. These small differences are sensitive to load.

| Case | ILP32 before / after | LP64 before / after |
| --- | ---: | ---: |
| Discarded C11 integer return | 19 / 12 | 22 / 12 |
| Disjoint memcpy, memmove and memset ranges | 28 / 10 | 28 / 10 |
| 300 held locks, one increment | 17 / 17 | 16 / 17 |
| 300 held locks, 500 volatile increments | 50 / 33 | 48 / 33 |
| 100 conditional releases, 128 increments under a common lock | 17 / 16 | 17 / 16 |

The 500-increment case used 62 MB before and 38 MB (32-bit) or 37 MB
(64-bit) after. The first two cases now get static proofs. An IR example
with a renamed POSIX mutex went from UNKNOWN to a static proof in 9 ms
on both widths. Malformed suffixes, an uninitialized C11 mutex and a
numeric return escaping to shared storage remained UNKNOWN. The observing
join took the ordinary path. The source, destination, variable-length,
program-defined memset and numeric-return race controls all failed as
expected on both widths.

Follow-up issues: none.
