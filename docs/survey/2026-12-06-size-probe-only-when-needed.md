# Ask for a memory size only where a symbolic one has no encoding

Issue #970 split the 444 DeviceDriversLinux64 ReachSafety runs of the
12-05 nightly that never finished a solve: 298 stop in the first walk, 146
in the first solve. Profiles of three of each group on main 2cb2818a found
the walk time of two of them (em28xx 97%, vxge 79% of the samples) in
`Walk::single`, called from `memoryFunction`: the query asking whether a
memcpy/memset length takes one value. #949 had found the same in xpc.

The range write (`Memory::writeRange`) encodes a symbolic length exactly,
so that query only chooses between two exact encodings. The walk now asks
it only where the range write cannot be used: a pointer into no known
object, an object of fields or elements, or a copy from an object of
fields (`Memory::supportsSymbolicWrite`, which follows writeRange's own
tests). Folding, the path's bounds and known-infeasible guards still settle
a length without the solver; scanf's %s and `constantSize` still ask,
since they need a constant.

The query also cut paths it proved impossible (#793). Where it is no
longer asked, such a path stays and the solve rejects it.
`infeasible_size_query` keeps the case that still asks (scanf's %s into a
heap object); `infeasible_size_symbolic` checks the verdicts of the others.

## Perf machine

`box/perf`, main 2cb2818a against d5553ace, three runs, 60 s CPU as CI:
64 DeviceDriversLinux64 tasks (40 that stopped in the first walk on 12-05,
12 with a verdict and 12 that stopped later, drawn at random) plus em28xx,
vxge and xpc.

- Verdicts: the same on all 66, eight correct in both. No task gains one.
- The first walk no longer stalls on many tasks, which shows in peak
  memory at the limit: vxge 4,436 to 339 MB, pcnet32 3,909 to 165 MB,
  usbcore 3,101 to 297 MB, via-ircc 3,015 to 167 MB, ivtv 3,253 to 163 MB.
  Five tasks that ran out of memory now time out instead (em28xx under
  ldv-challenges, both mwifiex, vmwgfx, mvsas), two that timed out now run
  out of memory (ipw2200, iuu_phoenix), and firewire-core now finishes its
  walk and stops at unsupported inline assembly (UNKNOWN) where it ran out
  of memory.
- Some tasks use more memory: xpc 1,252 to 5,179 MB and the
  ldv-consumption em28xx 1,557 to 3,824 MB, both still timing out.

`box/perf --tests`: esbmc/32_floppy walks in 1.55 s instead of 12.58 s
but solves in 42.95 s instead of 24.68 s (38.00 to 45.15 s wall, verdict
unchanged). This is #831's effect: the walk-time queries trained the
solver for the final solve, and fewer queries train it less.

Results: `~/box/perfdata/results/20261206-073507-2cb2818a-d5553ace` and
`20261206-081640-2cb2818a-d5553ace` on the perf machine.

## Tests

`ctest -L vereda`: 2,254 passed, the usual four skipped.
