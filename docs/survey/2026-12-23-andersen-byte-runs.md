# Coalescing Andersen byte ranges

A partially overwritten pointer needs an unknown target. A pointer read
as bytes may escape. Previously the 65th distinct byte access of either
kind could also affect a distant pointer field in the same object, even
when all the accesses formed one contiguous range.

The two effect maps now keep sorted unions of touching or overlapping
half-open intervals. A new interval may bridge several existing runs.
Fields that already exist receive the precise new access and fields
created later see the same union. Unknown writes still invalidate the
whole-object summary. An unknown size, a wrapped endpoint or a 65th
disjoint range still triggers the conservative fallback. The graph work
budget stays unchanged.

## Measurements

Direct IR tests on main 63d43e5e7 and the change used 63, 64 and 65
two-byte loads or stores, spaced one, two or three bytes apart, with
32-bit and 64-bit pointers. Both versions tracked the one-byte overlap
with the first pointer. On main all three spacings lost precision on a
distant second pointer at 65. The change retained precision for the first
two spacings and kept the fallback for the three-byte spacing.

A synthetic C packet has an output pointer followed by a 1024-byte payload.
Main stores the address of a global in the pointer and performs N individual
consecutive payload stores before creating a worker. The worker writes
through the pointer while main writes another global and then joins.
The race twin uses the same global for both writes. Both binaries ran
the same Clang 23 bitcode with the no-data-race property. Times are
median verifier milliseconds across seven alternating pairs.

| Stores | Safe, main | Safe, change | Race, main | Race, change |
| ---: | ---: | ---: | ---: | ---: |
| 63 | 10 | 10 | 62 | 63 |
| 64 | 10 | 10 | 62 | 61 |
| 65 | 91 | 10 | 63 | 61 |
| 128 | 107 | 10 | 73 | 71 |
| 1024 | 298 | 19 | 217 | 214 |

The static race proof succeeded for all safe sizes with the change.
Main needed the full walk above 64. All racing twins reported FALSE_DATARACE.
The focused Vereda suite passed 777 cases with four skips.

Follow-up issues: none.
