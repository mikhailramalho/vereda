# Proving an open bound without fixing address order

The weekly comparison in #2311 showed a large increase for
`esbmc-unix2/23_picosat-846_01`. The reference 6fe6edd88 predates
#2229, which allows observed objects to be placed out of allocation
order. Reverting that change would hide real failures. On d6a162dec
the first two solves took 0.46 and 0.66 seconds. The driver then
revisited bound 2 to settle the proofs deferred by #2304. This walk
took 0.056 seconds and solving took 11.21 seconds. The final walk
had 587 objects and eight checks.

## Reasoning

The existing chain gives a witness for an open cut. Every placement
admitted by the chain fits the free order. The other direction fails,
so the same model cannot prove that no safety check fails.

Before emitting free-order separation, query the pending violations
together without assuming the chain literal. The exact constraints
would set the literal false and add separation. Every exact model
therefore satisfies this weaker set of constraints. An UNSAT result
discharges the pending checks, including unsupported coverage and
earlier cuts. Later cuts and induction candidates retain their status.
A SAT result could use overlapping objects. Both SAT and UNKNOWN
leave the verdict untouched and take the ordinary exact replay.
This costs one extra query when the relaxation is inconclusive.

The asserted solver needs renewal first so neither its previous
query nor the assumed chain can exclude a counterexample. The
assumption solver already drops its assumptions. The bound schedule
and the first two PicoSAT solves stay unchanged. The three pending
PicoSAT violations are jointly UNSAT without enforcing separation.

## Measurements

I built release binaries with LLVM 23.1.6 and Camada 0.27, using
Bitwuzla 0.11.1. The same fixtures and RUN flags were used throughout.
On 6fe6edd88 PicoSAT took 1.50 seconds and 102 MiB. On 436e1b19d
(#2229) it took 6.81 seconds and 399 MiB. That revision paid for
free order at both bounds. On d6a162dec the cost had moved into
the exact replay.

Wall seconds include the frontend. Each main and changed pair ran
on CPUs 10–19. The PicoSAT default peak RSS in the first pair fell
from 546 to 120 MiB. Final replay solving took 0.81 seconds.

| Case | d6a162dec | Changed | Both verdicts |
| --- | ---: | ---: | --- |
| 23_picosat-846_01 | 13.72, 12.72 | 3.00, 3.10 | UNKNOWN at 2 |
| Same with --incremental-solver | 8.51 | 1.90 | UNKNOWN at 2 |
| github_1068 | 7.41 | 7.21 | UNKNOWN at 8 |
| github_223 | 65.28 | 65.08 | FAILED |
| incremental_resume_nested_deep run 3 | 36.05 | 36.15 | SUCCESSFUL |

The latter three cases did not use this shortcut. The initial
reference and main comparison took 60.97 and 63.37 seconds for
github_223 and 34.84 and 35.14 seconds for the deep loop. Those
differences were smaller than the weekly report. github_1068
did reproduce a separate increase in solving at bound 8.

The focused CTest run covered solver verdicts, chain order, layout,
incremental solving and unwinding. 212 tests passed and both existing
KNOWNBUG variants of layout_onepast_deref_loaded_fail skipped. The
solver tests cover UNSAT, UNKNOWN and a failure hidden by the chain
in both the asserted and assumption paths.

Follow-up issues: #2311
