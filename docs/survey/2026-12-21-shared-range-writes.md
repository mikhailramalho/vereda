# Sharing the byte written across whole-pointer partitions

On 835a38369 a diagnostic build counted 450,355 array equations during
the first base walk of the LDV Linux 3.4 simple vmwgfx main3 input.
The older 416,980 count did not reproduce exactly. Most equations came
from one dispatch. Its choice graph held 99 directly visible copy
arrays and a hundredth behind stores. There were 4,134 symbolic
96-bit object/offset indices. Constraining every reachable lambda at
each index produced 413,400 equations for that dispatch alone.

For a single copy or fill, the whole-pointer index determines both
membership in the written range and the new byte. The destination
partition affects only the byte outside the range. At a given read
index, replace each such lambda by the same representative inside,
or by its own old array outside. Replaying the intervening stores
and choices preserves their priority in either case. The rebuilt
arrays are cached independently of the index. A native array with
no lambda stays unchanged. Mixed writes, offset-indexed partitions,
havoc and provenance keep their original handling.

| First base walk equations | Main | Shared write |
| --- | ---: | ---: |
| Copy bytes | 426,908 | 11,147 |
| Fill bytes | 16,926 | 16,926 |
| Copy and fill provenance | 6,457 | 6,457 |
| Flush | 64 | 64 |
| Total | 450,355 | 34,594 |

Distributing reads through nested array choices instead expanded many
reads through stores. The unrestricted prototype failed to finish the
walk in 300 seconds. Restricting it to choices with multiple reachable
lambdas still cost 132 seconds and 3,294 MB for the walk.

## End-to-end checks

Release builds with LLVM 23.1.6 used explicit binaries through the
SV-COMP wrapper, the unreach-call property, -m64, --incremental-bmc
and --k-induction. The host was shared. The local external wall cap
was extended to 300 seconds to reach the solver. Both builds used
a 5,859,375 KiB address-space cap, which differs from BenchExec's
resident memory accounting. Both tasks expect FALSE.

Main3's walk took 77.285 to 34.158 seconds and 2,886 to 2,289 MB,
with 79 checks on each build. A separately instrumented run of each
build saw one initial Bitwuzla query and no completed query.
Both full runs ran out of memory there, after 160.92 and 128.03
seconds respectively (peak RSS 5,131,412 and 4,345,388 KiB).
Neither produced a verdict. The reduction in walk cost does not
resolve the solver's memory demand.

In 60-second diagnostic samples of the LDV consumption vmwgfx main2
task, the base and candidate emitted 1,017 and 349 array equations
respectively. These are partial walk counts. Both full runs timed out
in the first walk before a backend query (300.43 and 300.38 seconds).
Peak RSS at cutoff rose from 5,071,136 to 5,368,708 KiB in this pair.
An earlier pair with the prototype measured 5,072,140 and 5,075,360
KiB. The cutoff does not guarantee equal progress through the walk.

## Controls

A local C stress control made N separate 4,096-byte calloc buffers.
Each buffer had a different store at byte 10 with a value from 1 to
4. Two independent nondeterministic selectors chose destination and
read buffer. The program copied a nondeterministic length from a
buffer full of fives, conditionally stored 5 at destination byte 8,
and checked N consecutive bytes of the read buffer starting at an
arbitrary offset below 1,024. Each byte must be at most 5.
Both builds ran with -m64 --unwind 1 and a 60-second external cap.

| N | Main wall seconds | Shared write wall seconds |
| --- | --- | --- |
| 16 | 10.52, 6.31 | 3.62, 3.71 |
| 32 | timeout, timeout | 32.56, 27.54 |

All completed runs proved SUCCESSFUL. At N = 32 peak RSS fell from
about 221 MiB at the cutoff to 141 MiB on completion. These are
synthetic controls and establish no additional SV-COMP verdicts.

All 365 focused CTests passed. The new 32- and 64-bit fixtures
exercise a copy followed by a possible overwriting store, and
two distinct fills whose ranges can differ. A local reach_error
variant of the second test gave failing witnesses on both builds.
Replaying their nondeterministic choices natively reached the error
in all four cases.

Follow-up issues: none
