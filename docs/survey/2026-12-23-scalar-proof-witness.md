# Scalar proof witnesses without a solver

The static unreach-call proof ("Invariant global loads exclude all error
calls") needs neither a walk nor a solver. When a correctness witness was
asked for, Vereda then walked the whole program once and asked one
satisfiability query per loop header, only to learn which loops are reached
and may carry an invariant. The verdict is printed after the witness, so a
slow walk or query lost a proof that was already complete. On the driver
`aty128fb` the proof takes 0.1 s and the first query did not end in a minute.
The time limit of the violation replay (#2551) does not cover this step.

## Change

The arrival evidence now comes from the IR. A header gets its invariant only
if it lies on the only path from the entry function, through calls that must
return. No solver is created. A header behind a branch, or after a call that
may not return, loses its annotation. The invariant itself was already proved
for every visit by the fixed point, and the verdict does not depend on this
step, so the change can only drop annotations.

## Measurements

Of the TRUE unreach-call driver tasks, 19 were proved by the static step but
unsolved in an older full run. With the SV-COMP wrapper, incremental BMC and
k-induction, 60 s and 8 GB:

| 19 drivers | Before | After |
| --- | --- | --- |
| TRUE | 1 | 19 |
| Timeout | 18 | 0 |

The times after the change are 1.2 to 33.5 s.

## Limits

Witnesses of this proof carry fewer invariants than before when the old
queries finished. The k-induction path makes the same kind of query after a
proof; this change leaves it alone, and nobody has measured whether it loses
verdicts there.
