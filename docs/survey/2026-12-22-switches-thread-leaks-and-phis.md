# Switch cases, final thread writes and PHI ranges

The walker caches a switch's labels by destination, in first-target order.
Sorting within one target gives unsigned contiguous runs. For a word of
width W and unsigned lo <= hi, the W-bit difference x - lo is at most
hi - lo exactly on [lo,hi]. Values below lo wrap above the upper bound.
Sorting splits the wrap from all ones to zero. Singleton labels and i1
Booleans keep equality tests. A dense set with several targets has one
range for the whole default exclusion. Both case guards and the default
use incoming facts. Explicit edges to the default block still join its
guard and each successor receives one arrival from the predecessor.

Threaded leak checking records final byte writes in event order. A known
address can match the same interned address, a symbolic offset on its
object, or a write with unknown owner. A known owner with symbolic offset
uses all writes on the object plus unknown owners. Merge the disjoint
lists by event index before applying the existing guard, clock and alias
tests. An unknown query owner still scans every write. Shared root reads
use the same index. No chronological inference comes from event indices.

At a PHI join, collect nonconstant bitvector results of up to 64 bits.
Compute all their unsigned hulls one arrival at a time. A new arrival
clears range scratch space. Queries reset traversal budgets and discard
scratch after reaching a budget. Missing or full-width intervals stop
that PHI's inference. Publish the surviving bounds in PHI order.

## Measurements

Release builds at ff7767578 and this change used LLVM 23.1.6, Camada 0.27
and Bitwuzla 0.11.1 on CPUs 10–19. Numbers below are mean millions of
user instructions from perf stat for complete runs in base, change,
change, base order. C inputs used -m32 and -m64. The two IR controls
used explicit 32-bit and 64-bit pointer layouts.

| Control | 32-bit base → change | 64-bit base → change | Verdict |
|---|---:|---:|---|
| Dense switch | 400.9 → 212.8 | 400.7 → 212.8 | SUCCESSFUL |
| Thread writes | 3248.0 → 2847.5 | 3319.6 → 2759.6 | SUCCESSFUL |
| Shared PHI input | 1297.6 → 1227.7 | 1297.5 → 1228.0 | SUCCESSFUL |
| thread_memtrack_alias | 320.2 → 320.2 | 391.4 → 391.6 | FALSE_MEMTRACK |

The switch has 512 consecutive i32 cases in four groups of 128. Each
destination checks its own interval. Its SMT dump fell from 73,518 to
922 bytes. One 64-bit solve took 44 ms on base and 3 ms on the change.

The thread control joins a worker which stores a heap pointer in a global
and writes 2,048 distinct global bytes under valid-memsafety. Its 64-bit
walk took 277 ms on base and 172 ms on the change. The PHI control joins
a sum of 80 zero-extended nondeterministic bytes with 512 distinct
constants. Volatile stores keep all 512 PHIs in the prepared IR.
The 64-bit walk took 18 ms on base and 7 ms on the change. Both controls
produced byte-identical SMT dumps at each width, as did the mixed-owner,
alias, partial-write and compare-exchange leak tests.

The regular regression harness used 4096 MiB and 300 s per run. These
single wall times vary under concurrent load.

| Test | Base → change, seconds | Peak MiB | Verdict |
|---|---:|---:|---|
| 32_floppy | 46.9 → 41.2 | 1237 → 1239 | FAILED |
| 32_floppy run 2 | 69.5 → 63.8 | 1255 → 1258 | FAILED |
| return_address | 7.7 → 7.1 | 103 → 103 | SUCCESSFUL |
| return_address run 2 | 74.4 → 69.8 | 124 → 125 | SUCCESSFUL |

The focused suite includes Vereda and imported switch, PHI, path-fact and
leak regressions. The three new IR tests were also run separately with
both pointer layouts against both binaries. Repeating a frontend width
flag on an IR input had left the layout unchanged, so the committed
tests specify their layout directly.

Follow-up issues: none
