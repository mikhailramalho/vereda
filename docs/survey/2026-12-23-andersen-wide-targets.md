# Charge wide points-to sets to the graph budget

On 63d43e5e7, the 513th distinct member of any points-to node invalidated
the entire graph. This included facts about independent singleton loads.
Discarding only the tail of the node and marking it unknown could miss
effects through those targets, including indirect calls and stores.

Keep every member in discovery order and charge each new node/object
pair to the existing two-million-change budget. Once exhausted, queries
still fail conservatively and the memcpy pair loop now exits immediately.
The separate 64-fact limit still discards exact offsets and hints when
necessary.

## Threshold probes

Release build, LLVM 23.1.6, CPU 10. For each N, build an LLVM module
that stores N distinct globals through one pointer slot, then reads
that slot and a separate slot initialized with a single global. The
table shows mean graph CPU time over ten constructions and peak RSS for
the complete probe process, including LLVM parsing.

| N | Main ms | Change ms | Main KiB | Change KiB |
|---:|---:|---:|---:|---:|
| 511 | 0.637 | 0.708 | 7908 | 7920 |
| 512 | 0.636 | 0.638 | 7920 | 7920 |
| 513 | 0.430 | 0.649 | 7916 | 7904 |
| 10000 | 8.865 | 42.962 | 19828 | 20720 |

At 513 and 10000 only the change completed the graph, recovered all N
members, and kept the unrelated singleton. Finishing a wide graph costs
more than abandoning it. The direct test also constructs 2048 loads from
a 1024-target slot to verify conservative exhaustion.

## Static race proof

A 64-bit C probe has a volatile table of pointers to N distinct global
integers. A worker writes through table[nondet_uint() % N] while main
writes a separate integer before joining. Run with --property no-data-race
--unwind 2. Median verifier times from three completed runs on CPU 10
were 12 to 12 ms at 511 and 13 to 12 ms at 512. At 513 the change proved
TRUE in 12 ms at 33 MB. Main timed out during the walk at 10 seconds
and also in a separate 20-second run at 687 MiB peak process RSS.
The direct race regression also changes the main write to alias the
last target and checks that the proof is refused.

There was no graph validity change on unprepared Clang -O0 -g -m32
bitcode for goblint-coreutils instrumented_interval_cp_comb.i, mv and dd.
The cp and dd graphs completed and mv exhausted on both builds. An
additional k-induction experiment adding wide tables to
kinduction_havoc_checked_set_safe timed out solving the first step
after 35 seconds on both builds.

All 741 selected Andersen, global-slot, invariant-candidate, induction
havoc, data-race, thread, step, pthread, recurrence and SC tests passed,
including a rerun after building the missing recurrent-set test.

Follow-up issues: none
