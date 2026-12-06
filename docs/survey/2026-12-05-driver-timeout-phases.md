# Where driver runs without a finished solve stop

Issue: #970. Action run [47447603301][action] (25febe36, SV-Benchmarks
55691fce, incremental BMC, 60 CPU seconds, 6 GB).

[action]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301

Of 2,221 ReachSafety DeviceDriversLinux64 runs stopped by a limit, 444 never
finished a solve, all at bound 1 and all past IR preparation. `stats.py`
already splits them: 298 never finished the first walk (preparation took
them a median 0.09 s, at most 2.6 s) and 146 finished it (median 1.9 s) and
were in the first solve.
The driver flushes each progress line since #871, so the last line a log
shows is the step the limit stopped; the report's old text, which said
output was flushed only after a walk, is corrected. MemSafety drivers split
the same way: 3 front-end errors (clang rejects a redeclared
`__builtin_va_copy`), 20 in the first walk, 20 in the first solve.

## What the first walk and solve were doing

One stack per task was taken with GDB after ten seconds on the box, from a
debug build of the same commit, with the same prepared IR as CI:

| Task | Stopped in (CI) | Stack on the box |
|---|---|---|
| linux-3.14 ipw2100 locking-spinlock | first walk | SAT query in the walk |
| linux-3.4-simple xpc main3 stateful | first walk | SAT query in the walk |
| linux-4.2-rc1 mpt3sas 43_2a | first solve | property SAT |
| ldv-challenges SFC alloc-spinlock | first solve | term building |

Both first-walk stacks are in `Walk::single`, called from
`Walk::memoryFunction`, inside Bitwuzla's SAT solver: the walk was asking
the solver for the one length a memory function (memcpy, memset) takes,
and that query, not term building, held it. #949 tracks these queries. The SFC stack, in `Terms::shapes`, `rangeOf` and `order`, was still
in its first walk; CI later reached the solve, and one stack cannot say
where that run's time went.

Follow-up issues: #949, #970.
