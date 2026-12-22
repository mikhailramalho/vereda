# Reuse guarded predecessor bounds in sequential consistency

## When order holds

For different threads, `ordered(a, b)` establishes a clock inequality
when b runs. It does not establish that a runs. An incoming lifecycle
edge can contribute only when b's guard implies the edge guard. In that
case the edge requires its source guard and the source precedes b, so
the source's own predecessor bounds apply too. A successful join may
have a narrower guard than its marker. A cycle of such dependencies
would force a strict clock cycle under the starting guard.

Store an exclusive event-index bound per predecessor thread. Adjacent
events in one thread with equal guards share a prefix until an incoming
edge arrives. At a new edge, extend the previous equal-guard prefix
with the new arrivals. A different guard starts a separate calculation.
Resolve dependencies on demand using an explicit stack. The first
prototype merged all earlier joins at each new spawn, taking 0.415 s
with 1,024 single-read workers versus 0.194 s on main. Chaining avoids
those merges. A prefix can still grow with the number of threads.

The distinction between clocks and guards exposed a missed execution
in the old sequenced-read shortcut. Suppose worker 2 joins worker 1
and writes 2 only on one branch. Worker 3 writes 3 after worker 2
finishes. On the other branch main joins worker 1 itself after joining
worker 3. Worker 1 can write 1 last. With symbolic pointers constrained
to alias, main's encoding accepted only 3 in the new clock-rank test.
The adjacent comparisons used the order conditional on the disabled
write of 2. Check each incoming candidate against the last clock of
each prior writer thread instead. Program order covers that thread's
earlier clocks even if the last store is disabled. The new encoding
admits 1 and 3, and rejects 0 and 2.

## Encoding

Keep each public 64-bit clock equal to its zero-extended definition.
Use the narrow rank and clock expressions directly inside SC. Thread
slots break rank ties, and same-thread slot comparisons use the whole
narrow clock. Bytes of one instruction still share their clock.

Index writes per cell, counting an RMW as both a read and a write.
Preserve the byte cuts, symbolic alias checks, snapshot eligibility
and strict exclusion of the reader's own clock. A foreign write known
to follow the read cannot supply an enabled source. A known earlier
write needs no additional clock comparison under the read guard.
Keep the store guard and alias predicate in both the common-value and
general encodings. Leave snapshot visibility comparisons in place,
since one snapshot can represent multiple guarded byte writes.

## Measurements

Matched Release builds with LLVM 23 and Bitwuzla against ff7767578.
The table gives median CPU seconds in sequentiallyConsistent alone
and process peak RSS in KiB over three runs, reversing the pair order
on the second run. The generated ledger has one initial byte write by
main, then a series of create/join pairs. Each worker has a start,
the stated number of fresh byte reads of that location, and an end.
These measurements exclude solving.

| Workers | Reads each | Main s | Changed s | Main KiB | Changed KiB |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 8,192 | 0.594 | 0.131 | 99384 | 97632 |
| 1 | 30,000 | 6.579 | 0.537 | 196744 | 192356 |
| 64 | 16 | 0.026 | 0.015 | 69160 | 68528 |
| 128 | 16 | 0.078 | 0.031 | 77300 | 71388 |
| 1,024 | 1 | 0.157 | 0.075 | 102092 | 88084 |

In a generated C control, main creates and joins a writer of 1 to a
volatile unsigned global, then creates and joins a reader. The reader
accumulates 8,192 straight-line `r |= x ^ 1` operations and asserts
zero. Both builds proved it at unwind 1. Walk times in two alternating
pairs went from 3.38 and 3.25 s to 2.88 and 2.86 s. Wall times including
compilation went from 22.13 and 21.06 s to 21.12 and 21.22 s. Solver
time dominated both runs.

All 56 paired regression controls agreed on exit code and verdict,
including conditional and cross-thread joins, repeated spawns, mutex
sections, heap forwarding, symbolic addresses, overlapping bytes and
RMW. The 64-bit sequenced reads test took 5.67 and 5.51 s. Its false
twin took 1.65 and 1.61 s. The expanded CTest selection had 776 passes,
35 existing FUTURE or KNOWNBUG skips and no failures. The separate
sanitized native SC replay passed.

On SV-Benchmarks pthread-wmm with ILP32, unreach-call and unwind 3,
both versions found each expected violation. Single paired verifier
times in seconds varied with solving. There is no consistent speedup
on this set.

| Case | Main | Changed |
| --- | ---: | ---: |
| mix001.oepc | 26.75 | 22.89 |
| mix001.opt | 18.39 | 19.76 |
| mix002.oepc | 19.38 | 18.73 |
| mix002.opt | 17.17 | 17.50 |

Follow-up issues: none.
