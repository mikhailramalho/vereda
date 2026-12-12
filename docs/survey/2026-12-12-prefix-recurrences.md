# Seeded prefixes and scalar counts (#1684)

The checkout at 7e3b39f2b contains written prefixes but lacks #1674.
This change includes the polynomial and address folds and their unit tests
from the local #1674 branch (875bafb23). Those folds collect one-variable
expressions modulo their original width, including separate arms of the
frame choices. Product scheduling stays unchanged.

## Why indp5 stops

At ILP32 the four stores in array-fpi/indp5 successively give
`(j+1)^2`, `2*j+1`, `j+1` and `1` on their common written interval.
The last loop has a single counter phi and a load/add/store on a stack
allocation of type `[1 x i64]`. The final assertion reads that cell.
The comparison binary proposes four written prefixes. Even with all four
identities, an arbitrary last-loop header could start with a wrong sum or
a counter already beyond N.

For a direct reduction into a one-element stack array, propose

    cur <=s bound
    cell = entry_cell + (cur - lo)

The difference and addition use the original bit width. The bound may be
sign-extended from a loop-invariant input. At an exit from `cur <s bound`,
the checked upper bound gives equality. For indp5 the entry cell and lo
are both zero.

This is a unit-sum invariant. The indexed load only selects a proposal.
Each entry and real back edge checks both conjuncts under its arrival
guard, reading the cell in that arrival's memory. The hypothesis restricts
the arbitrary header guard. A non-unit element, skipped update or overshoot
can refute the claim. The prefix protocol rechecks it in each transition
using the hypothesis.

## Preceding-index stores

For a positive constant start lo and `a[i] = a[i-1] + d` with constant
increment (also subtraction), read the seed from the immutable entry
snapshot. At each written index j propose

    entry[lo-1] + (j - (lo-1)) * d

The count fits the counter width under the existing checked prefix bounds.
Resize it to the element width before modular multiplication. The seed
itself and every other byte outside the interval stay in the entry frame.
The arbitrary-offset comparison checks the first store as well as the
inductive case. LLVM may put the decrement inside the index cast or split
off a negative byte displacement from the indexed address. Both encode the
same recurrence. A different source array or variable increment needs a
separate derivation.

## Retained state

All 19 RSS cases from #1674 resumed an inductive step at bound two on the
comparison binary. A checkpoint retains the frame, claims, trace position
and binding rollback information. Restoring it truncates the trace and
checks but keeps the term builder and solver. The base walk also survives.
A high-water mark alone cannot attribute growth to any of these owners.

After a strengthened step, release the recomputable literal, implication,
condition-bound, constant-select and substitution caches and range scratch.
Keep term identities, global bounds, lambda definitions and reductions,
constraints and the checkpoint. A walk without a checkpoint would be
replaced at the next invocation, so release it as soon as the step returns.
For a later measurement, record live bytes by owner at identical completed
bounds before and after each step and at base resume. Separating surviving
terms from backend storage will require allocation accounting. Reclaiming
arbitrary terms would require tracing checkpoint and solver roots, including
captured lambda operands and identity-keyed tables.

## Validation

With incremental BMC, k-induction, unreach-call and ILP32 through bound 2,
main d7e67cdc8 gave 4 FAILED and 23 UNKNOWN on 27 array-fpi tasks. The
change proved indp2 through indp5 at bound 1 and retained all four FAILED
answers on their false twins. The 19 RSS cases remained UNKNOWN and resumed
at bound 2. Every definite answer matched its YAML. These runs check
verdicts only. Later peak memory remains unmeasured.

The regression starts with 1, adds 3 per element and subtracts three times
the index. Summing from 7 gives 7+n. Changing the increment to 4 refutes
the result at n=2. On both widths main was UNKNOWN through 8 on the safe
case, which now proves at 1. Both binaries found the violation. ASan and
UBSan runs agreed at input 3, natively for LP64 and under QEMU for ILP32
after the sandbox rejected native i386 execution.

Follow-up issues: chained and variable differences, scalar SSA reductions and non-unit sums, later-bound allocation accounting, exact-product scheduling (#1363).
