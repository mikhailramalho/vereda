# Index heap holder names within each invocation

The text counterexample needs the lexically first eligible local holding
the same heap base. A reverse map removes a local from its old object on
every reassignment, even if the new value cannot be printed. Each object's
ordered names allow the first eligible match to end the search. Keep the
full pointer, type, file and earlier-line tests. This uses extra storage
per live name and can still visit every name on one object when none
qualify.

I timed printCounterexample directly on a synthetic Trace with one frame.
For N objects the first N assignments bind p0 through p(N-1) to heap
bases and the next N bind new names to those bases in the same order.
The common case uses one shared base for all 2N assignments. The location
line increases at each assignment. Terms are 32-bit constant object IDs
above 64-bit zero offsets. Each trace prints into a raw_string_ostream.
All output compared byte for byte. This isolates rendering from solving.

Release 98d570955, LLVM 23.1.6. Median milliseconds of four paired runs,
alternating order.

| Assignments | Objects | Main | Indexed |
| ---: | ---: | ---: | ---: |
| 200 | 100 | 0.64 | 0.35 |
| 2000 | 1000 | 44.16 | 2.77 |
| 10000 | 5000 | 1262 | 14.5 |
| 10000 | 1 | 2631 | 18.4 |

277 focused CTests passed with one marked skip. The new lexical holder
test checks replacement and tie breaking at both pointer widths.

Follow-up issues: none
