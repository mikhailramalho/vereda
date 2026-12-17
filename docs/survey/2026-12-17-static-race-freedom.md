# Proving race freedom before SC exploration

For #2077, the no-data-race property can finish after IR preparation
when every conflicting pair has a proof. A failed proof leaves the
ordinary SC check in charge. This shortcut cannot discharge other
properties in a combined run.

## Proof

The analysis collects byte ranges by global object. It requires a known
object extent and an in-bounds constant offset for every memory access,
including the handle write at thread creation. It refuses unresolved
addresses, pointer stores, escaping thread arguments, opaque calls and
unmodelled memory effects. A direct helper inherits the caller's
protection and must restore it on every return. Control-flow merges and
loop back edges must agree on held locks and verifier atomic depth.

An access pair is harmless if the byte ranges are disjoint, neither
access writes, both accesses are atomic, or both hold a common static
mutex. Atomicity belongs to individual instructions or verifier regions.
Reading an atomic object with a plain instruction gives no protection.
Static mutex recognition is shared with the SC walker, including the
debug type check for anonymous aggregates.

Each direct creation in the initial thread identifies a worker. Two
calls of the same function can overlap. A creation in a cyclic component
can overlap itself, so the comparison includes each write paired with
itself. A main-thread access unreachable from a creation precedes the
worker whenever both occur. For the opposite order, the join must
dominate the access or the next creation. Its handle must come from a
private slot with one dominating, non-repeated creation and no possible
intervening write or lifetime change.

## Measurement

The ESBMC successes from run 49031572327 contain 518 TRUE and 195 FALSE
rows. The duplicated caslock control gave UNKNOWN in both runs. The table
counts each of the 712 distinct tasks once. The three-second wall limit
includes compilation and the address-space cap is 4 GiB. This sample
measures coverage on ESBMC successes only.

| Version | Expected | Static proofs | TRUE | FALSE_DATARACE | UNKNOWN | Time limit |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 891a4e390 | TRUE | 0 | 390 | 0 | 25 | 103 |
| Static check | TRUE | 407 | 460 | 0 | 25 | 33 |
| 891a4e390 | FALSE | 0 | 0 | 121 | 54 | 19 |
| Static check | FALSE | 0 | 0 | 122 | 54 | 18 |

Three further TRUE verdicts and one further FALSE verdict arrived within
the time limit during SC exploration. Those four varied across repeats
and are excluded from the gain attributed to the static proof.

Of the static proofs, 340 replaced an existing TRUE and 67 replaced a
time limit. All 67 were confirmed by the static check with a 100-second
wall limit and a 6 GiB address-space cap. The earlier 100-second SC
measurement at 4d86c6bb9 included 65 of these tasks. It reached the
time limit on 54, the memory limit on three and TRUE on eight.
The short-run gain therefore includes faster proofs as well as newly
solved tasks.

Follow-up issues: none
