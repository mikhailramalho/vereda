# Build provenance summaries for their current consumers

A full-pointer provenance array can outlive the set of objects that
originally shared it. A separate partition reads the unqualified edges
and the bag for its own object ID. On a store with a symbolic destination
or a range copy with many destinations the summarizer used to merge
pointer edges for all possible IDs, even when only one partition still
used the array.

Index the current full-pointer partitions by provenance identity and
object ID once per graph. Limit the object-specific store and bulk copy
merges to those pairs. The original set of possible stores still decides
whether an exact edge needs a guard. Shared memory reads every bag.
Historical copy sources get a distinct summary keyed without current
known-byte filtering, so overwriting the source cannot hide the copied
pointers. Offset-indexed arrays and unqualified edges use the same
all-object bag as before.

## Measurements

Release builds from e858b2250 with LLVM 23.1.6 and Bitwuzla. The
ldv-consumption vmwgfx main2 run used vereda-wrapper.py with
`--incremental-bmc --k-induction -m64`, unreach-call.prp, a 300 s
wall limit and 5,859,375 KiB of address space. In a diagnostic pair,
count duplicate insertions into a pointer bag within each invocation of
Memory::pointers. Read cumulative process CPU and current resident memory
at the end of that invocation. Each row gives base then patch.

| Graph | Edges | Duplicate insertions | CPU seconds | RSS MiB |
| ---: | ---: | ---: | ---: | ---: |
| 40 | 69,357 | 19,493,410 → 235,050 | 47.10 → 37.63 | 1,672 → 1,458 |
| 64 | 132,742 | 43,110,489 → 403,764 | 110.39 → 84.31 | 3,523 → 3,112 |
| 77 | 174,658 | 46,629,394 → 587,783 | 208.91 → 168.59 | 5,324 → 4,717 |

All 77 common graphs matched in edge count and endpoint checksum.
These measurements omit guard contents. The last completed graph
advanced from 77 to 80 before memory exhaustion.

The ordinary pair still exhausted memory during the walk. Wall time to
exhaustion rose from 216.98 to 249.23 s and peak RSS from 5,454,900 to
5,512,136 KiB as the walk advanced farther. Neither run gave a verdict.

The focused suite passed 840 tests including the new two-owner case with
and without shared backing at both pointer widths. Both builds passed
58 paired fixture files covering copy sources, external calls, memory
tracking and havoc. Their 24 emitted SMT dumps matched byte for byte.

Follow-up issues: none
