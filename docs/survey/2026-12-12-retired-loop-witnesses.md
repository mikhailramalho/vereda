# Retired loop invariants in correctness witnesses (#1268)

## Reproducer

With the unreach-call property, k-induction and witness output enabled,
main proves `kinduction_finished_candidates_safe.c` at bound 1. It reports
that it kept the first loop's range for x, yet the YAML contains
`content: []`. The check at retirement succeeded. Retirement then cleared
the step evidence, and no subsequent step needed to check that header.

## Which evidence counts

The driver now considers two sources of proof after induction succeeds.
An active candidate still needs both entry and step checks. For a retired
loop the driver reads the saved base result for the original candidate
and requires that the same predicate at the same header survived in the
shared step list. Matching by predicate matters because dropping an earlier
candidate changes positions in the step list. Looking only at the original
list could bring back a candidate previously rejected by a step.

The retirement rule from #1224 supplies the universal part of the proof.
All predecessors have retired and the base has discharged the loop's
completion obligations, so every reachable header visit, including the exit
visit, is covered. The base checked the guarded violations without assuming
the candidate. Only an explicit Holds result counts. Summaries that skip
visits invalidate that evidence. Neither a prefix proof nor completion
alone qualifies.

Both paths require an exact C expression and a feasible base arrival.
The serial driver and parallel base worker use the same SAT query on the
arrival guard. The parallel step consumes the worker's answer for the
current bound. A missing retained walk still leaves the witness empty.
The change affects only unreach-call correctness witnesses and leaves
candidate selection, assumptions and verdicts unchanged.

## Regression cases

In `witness_retired_safe.c` a no-op assertion proposes a false upper bound
of 3 for z. The first loop increments x and z together to 7. Its exit
therefore refutes that bound, while the base proves the inclusive range
0 through 7 for x. The second loop's step proves s stays zero. The test
requires both source predicates and excludes the rejected range.
The failed twin reaches the error on iteration twelve of the second loop,
after retirement. It requires a violation sequence without invariants.

## Validation

On both data models the original reproducer now exports
`(x >= 0ULL && x <= 7ULL)` at its first while. The new safe case also
exports the equality of z and x, encoded with wrapping unsigned arithmetic,
and retains the active loop's `(s == 0ULL)`. Serial and parallel induction
agree. All six new regression runs passed. Across 52 witness-enabled runs
of 23 finished-loop and witness programs, main and the changed binary
both returned 26 SUCCESSFUL and 26 FAILED, matching the expected verdicts.

Clang ASan and UBSan runs with each initial bit and twelve loop iterations
returned zero for the safe case and aborted at the intended error in the
twin. The 64-bit binaries ran directly. Direct 32-bit execution received
SIGSYS in the sandbox, so the 32-bit binaries ran under qemu-i386.

Across both halves of the Vereda label, 5,364 tests passed, eight were
skipped and two failed. The initial runs reached their caps and resumed
from the remaining test names. On individual retry, both
`source_invariants` and `guarded_witness` reached the final 64-bit ASan
execution, where shadow memory reservation exceeded the 8 GiB address-space
limit imposed after the new tests' sanitizer runs.

Follow-up issues: None for #1268.
