# The known-byte map's remaining cost: nothing left to remove in memory

Recorded 2026-12-05.

Issue #572 named two costs of `memory::Trie<Cell>` (`src/memory/cellmap.h`): copying the
path from the root on every write, and `flushObject` visiting every known byte. #582
removed the first: `Trie::set` changes in place the nodes one map holds and copies only
from the first node another map shares. A second investigation on the issue tried bulk
inserts for runs of bytes and a leaner object walk, and found no gain. This entry profiles
main again to see what is left, and tests the one lever the profile points at.

Main is 51ac7722, Release and RelWithDebInfo builds with LLVM 23.1.6, camada from the main
checkout's dependency directory and mimalloc 3.7.0 (built in, as the shipped binary is).
The tasks are the issue's four, from SV-Benchmarks 55691fce, run as BenchExec runs them:
`-m32 --incremental-bmc --property-file unreach-call.prp`. Measured on the main
development machine, pinned to cores 70-79, one run at a time.

## Profile

`perf record -g` at 999 Hz on a RelWithDebInfo build with frame pointers. "Own" counts
samples in the trie's frames and in the allocator under them, not in the callbacks it
calls (term building inside `flushObject`'s walk), as a share of all samples:

| Task | Own `Trie<Cell>` | from `storeBytes` | from `Memory::ite` | from `flushObject` | freeing arrivals |
|---|---:|---:|---:|---:|---:|
| `copysome1-1` | 8.9% | 4.5% | 0.6% | 2.3% | 1.4% |
| `array_ptr_single_elem_init-2` | 8.9% | 3.3% | 3.4% | 0.5% | 1.6% |
| `standard_running-1` | 1.5% | | | | |
| `mono-crafted_10` | 1.8% | | | | |

The issue measured 16.6% and 15.4% on the first two with glibc's malloc and before #582.
Under `storeBytes`, about 1.8-2.0% is the descent itself and 2-3% the copy of a path
from a shared node (`insert`, the nodes it allocates, the old ones it releases). The
paths are shared because the walker keeps a block's arrivals alive while it walks the
block (`Walk::block` in `src/walker/walker.cpp`): the state it walks shares the map with
each arrival's, so the first store after every join copies a path, and the arrivals free
theirs when the block ends.

## Releasing the arrivals' states before the block (rejected)

An uncommitted two-line walker change cleared each arrival's memory state after the join
and the phis, before `walkInstructions`, so the stores could change nodes in place. Three
rounds, base and experiment alternated per task, summed walk seconds, median:

| Task | Main walk | Experiment walk | Main peak | Experiment peak |
|---|---:|---:|---:|---:|
| `copysome1-1` | 8.82 | 8.55 | 1510 MB | 1511 MB |
| `array_ptr_single_elem_init-2` | 14.19 | 14.29 | 1385 MB | 1385 MB |
| `standard_running-1` | 12.70 | 12.56 | 963 MB | 962 MB |
| `mono-crafted_10` | 21.11 | 21.97 | 3895 MB | 3895 MB |

Verdicts match. `copysome1-1` gains 3%, within the spread of its runs (8.0 to 8.8 s on
main), and `mono-crafted_10` loses 4% in every round. The trie's copies are replaced by
other work rather than saved, so the change is not proposed.

## Decision

No change is made. The per-write path copy the issue was opened for is gone; what the
trie still costs is its descent per byte (a cost of its depth, which bulk inserts did not
reduce), path copies after a join (which releasing the arrivals did not turn into a
gain), and the frees when states die. Each is under 3% of a walk on these tasks, below
what these measurements can tell from noise. A different map (wider nodes, fewer levels)
would be the next step, and only a profile where the trie's own share is well above the
10% seen here would justify it.
