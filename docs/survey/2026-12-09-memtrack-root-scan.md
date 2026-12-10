# The memtrack root scan at every return and exit

Issue #1243: under valid-memsafety, `Walk::untracked` collected the register
roots of every active frame at each `ret` and each exit arrival. For each frame
it searched the blocks reachable from the stop, read every debug record, and
tested every argument and instruction for a pointer type. Nothing was kept
between calls, and the scan ran even before the program allocated anything.

## What was measured

The probe is a `main` of N straight-line statements that calls a three-line
helper M times, with and without one `malloc` at its start. Each helper return
scans `main`. Walk times in seconds on the loaded main machine, one run each,
CPUs 50-51; every run is VERIFICATION SUCCESSFUL.

| heap | N | M | main a6952a15 | early exit | early exit + cache |
|---|---:|---:|---:|---:|---:|
| yes | 10,000 | 2,000 | 2.29 | 2.31 | 0.39 |
| yes | 20,000 | 2,000 | 2.99 | 3.18 | 0.40 |
| yes | 20,000 | 4,000 | 9.63 | 10.06 | 0.78 |
| yes | 40,000 | 4,000 | 13.90 | 13.87 | 0.82 |
| yes | 40,000 | 8,000 | 72.91 | 53.82 | 1.58 |
| no | 10,000 | 2,000 | 1.99 | 0.06 | 0.06 |
| no | 20,000 | 2,000 | 2.70 | 0.07 | 0.07 |
| no | 20,000 | 4,000 | 8.15 | 0.13 | 0.13 |
| no | 40,000 | 4,000 | 11.19 | 0.13 | 0.13 |
| no | 40,000 | 8,000 | 34.40 | 0.27 | 0.24 |

On main the walk grows three to five times when M doubles. With both changes
it doubles with M and does not move with N. Peak memory is the same in every
column (within 1 MB).

A `perf` profile (cycles:u, 499 Hz, self time, no call graph because the binary
has no frame pointers) of the heap probe at N 20,000, M 4,000 on main: the walk
is 9.1 s of 13.5 s, and `Walk::leaks` with `Walk::untracked` inlined (20%),
`ir::debugRootRecord` (13%), `Walk::untracked` (10%), `SmallPtrSet` inserts
(10%), `DbgMarker::getDbgRecordRange` (3%) and `Instruction::comesBefore` (2%)
make up 58% of the run, about 87% of the walk. `Memory::trackLeaks` is under
2%. The probe without `malloc` gives the same picture.

The tasks of #1017 do not show this scan. On `ntdrivers/floppy.i.cil-3`
(-m32, FALSE_MEMTRACK, walk 1.6 s, solve 8.6 s) `Walk::leaks` and
`Walk::untracked` together take 0.1% of the run; on `memsafety/lockfree-3.3`
(-m32, FALSE_MEMTRACK, walk 3.7 s, solve 53 s, 109 s in all under `perf`) they
are below 0.1%. Both are solver time, and what walk time they have is in the
memory stage. The changes below leave both runs as they were: floppy solves in
7.8 s before and after, lockfree in 61.7 and 61.8 s, same verdicts.

## What changed

Early exit. The memory stage remembers its lowest heap object id
(`Memory::anyHeap`), and `leaks()` makes no valid-memsafety claim and collects
no roots while the object table holds no heap object. No path walked so far has
allocated, so none can have lost an object. One thing shows in the output: a
program that never allocates no longer registers the forgotten-memory claim, so
its check count drops by one. Before, that claim was registered and folded to
false. The exit graph also no longer counts arrivals before the first
allocation; those arrivals could only precede every entry of the graph, and
exit guards are disjoint, so the intervals the graph builds select the same
paths.

Cache. `Walk::rootValues` reads from a function, once, the arguments and
instructions whose type holds a pointer (in the order the scan visited them)
and the pointer-typed values its debug root records name, each with its
variable. A call then tests only those values: `enc.bound`, the `coarseRoots`
test for named ones, and `usedAfter`. The block reachability search runs only
when the first bound, unnamed value asks for it. The roots collected and their
order are the same as before.

The issue suggested a cache per (function, stop instruction). That table is
quadratic in memory for a long function with many calls, which is the shape
that made the scan slow, so the cache is per function and the per-stop part
(`usedAfter`) stays computed. On the probe that part no longer measures.

## Tests

`memtrack_first_allocation_false.c` and `_safe.c` have a return and an exit
before the first allocation, then two more returns of the same callee, one
while `main` holds the object and one after it dropped or freed it. Natively
at -m64 under ASan and UBSan the false one reports the leak and the safe one
is clean; this machine has no 32-bit ASan runtime, so -m32 was not run
natively. The 308 memtrack, memcleanup, leak and memsafety tests pass with
both changes (304 before the two new files), with no verdict changed.

Follow-up issues: (1) after these changes the probe's time is IR preparation,
4.4 s of 13.5 s at N 20,000 and most of the 13 s wall at N 40,000, with
`DominatorTree::dominates(Value, Instruction)` at 53% of the patched run and
`ir::writtenBeforeRead` (src/ir/load.cpp, a store-dominates-load test for every
load of an alloca) the likely caller: one local stored and loaded N times in
one block is quadratic there. Not confirmed with a call graph. (2) #1017's cost
on floppy and lockfree is not this scan; it is solver time and the memory
stage, as the 2026-12-06 entries say.
