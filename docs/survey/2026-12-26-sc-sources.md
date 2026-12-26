# SC regions, prefixes and local sources

A library call can contribute byte accesses from different buffer arguments
at one clock. Pass the actual LLVM pointer to the points-to partition and
start a new span at each access. Distinct guards at the same clock must
still be checked separately. If a complete partition is unavailable, use
the object parts of the ledger addresses only when every one is concrete.
A missing object otherwise leaves the entire unknown region together.

The collector certifies consecutive slots for balanced outer markers only
when each intervening event, including the closing marker, requires the
begin. The implication may follow through consecutive guards. Alternative
starts or exits retain general exclusion. When every end is paired this
way, balance forces it to close its own start. Distinct thread slots keep
foreign events outside a closed section. A cut before the end still
excludes every later foreign action. The last enabled rank of each other
thread is enough, with the same thread-ID tie rule as ordinary clocks.

The read-from constraints now reuse the filtered sources. The last local
source in the same certified section may supply a read directly if its
guard follows from the read, its address and width agree, and no surviving
same-clock alternative competes. This compares the complete stored value,
including tags. Conditional overwrites and unresolved aliases still use
the ordinary source rule. Closure can also hide a replaced write from a
foreign observer even when the prefix might stop before the replacement.

Every continuation choice remains in the formula. When guards narrow and
the incoming edges were unconditional at their destinations, a successor
can reuse the preceding proof of order. A branch that drops that guard or
a conditional join preserves the full search for newly applicable edges.

## Measurements

Three LP64 runs per version at bound one against main 47bbd4a0c. Times
are median total milliseconds. Bytes count dumped SMT-LIB.

| Case | Main ms | New ms | Main bytes | New bytes |
| --- | ---: | ---: | ---: | ---: |
| 15 atomic sections with local readback, competing writer | 477 | 69 | 215719 | 51902 |
| Same, final check inverted | 225 | 43 | 215719 | 51902 |
| Shared handle, symbolic unrelated write, eight cells written twice | 93 | 62 | 42129 | 32546 |
| Same with one store per cell | 41 | 43 | 22601 | 23419 |
| sc_sync_atomic_observer_false | 19 | 18 | 12236 | 11941 |

The 15 sections used 38 gap variables instead of 98, and zero source
clocks instead of 15. The shared handle case with competing stores used
8 source clocks instead of 32. With one store per cell the additional
concrete span constraints slightly increased formula size. In a separate
instrumented comparison changing only prefix reuse, incoming edge checks
fell from 17 to 2 on the competing stores and from 12 to 8 on
sc_sync_atomic_block_safe. These are local controls, not suite estimates.

Follow-up issues: none.
