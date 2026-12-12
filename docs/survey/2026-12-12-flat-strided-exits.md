# Checked overshoot bounds for flat and sequential loops

The [original count](2026-12-08-inner-exit-shape-count.md) found spurious
induction states in half_2 and vnew1. The supplied main binary (d7e67cdc8)
already proves both ILP32 unreach-call properties at bound one. Both loops
decrement k. That makes the additional recurrence pass propose the distance
from k's initial value together with the counter bound. See also the
[unsigned proof](2026-12-12-vnew1-overshoot-step.md).

Two related cases still give UNKNOWN at bound one. Removing the decreasing
accumulator leaves the source counter without a bound relative to n. Also,
when a later loop updates its own copy of the counter, the existing
sequential range producer only follows unit increments. A fact about the
first loop's final value cannot constrain a fresh value of that copy after
havoc.

## What the retry proposes

For a positive fixed stride s greater than one, suppose the counter starts
at or below n and the addition stays in range. With a strict guard, the
last value before an increment is at most n - 1, so the first failed test
has 0 <= i - n < s. With an inclusive guard the corresponding interval is
1 <= i - n < s + 1. The strict case includes starting at n.

The existing retry after an inconclusive step now asks for the source
bound on flat strided loops independently of any accumulator. At the
source header the proposal is only the upper half of the relation.
It applies before the first iteration too. The failed guard supplies the
lower bound on the normal exit edge. Signed comparisons guard the proposal
by start <= n, so negative limits can skip a loop starting at zero. For
nonzero unsigned starts the unconditional proposal can fail on entry.

The sibling loop receives a separate proposal for the full interval on
its own phi, following exit copies through the existing SSA traversal.
An incoming merge, offset or subsequent update can invalidate it. The
step checks initiation and preservation for each claim. In particular,
an increasing copy can leave the interval even when the source bound
holds.

Both representations use bit-vector subtraction at the source width.
The source tests a signed difference and the receiver tests membership
in a small residue interval. Neither operation assumes that mathematical
subtraction fits or that the stride cannot wrap. A modular alias may
leave the proof inconclusive. The property still has to follow from the
checked claims and the actual path conditions.

## Verification

The two named unreach-call tasks, half_2.i and vnew1.c, give SUCCESSFUL
at bound one on both supplied main and the changed build with incremental
BMC and k-induction. Neither answer changed. The new regressions disable
array-loop summaries to exercise induction. The table holds separately for
-m32 and -m64. Both main and the unmodified worktree (79346ef2) give the
before column.

| Fixture | Before | After |
| --- | --- | --- |
| Signed strict stride two, later read | UNKNOWN | SUCCESSFUL at bound one |
| Same read without the nonnegative limit guard | FAILED | FAILED |
| Unsigned inclusive stride three, later decreasing copy | UNKNOWN | SUCCESSFUL at bound one |
| Same copy incremented instead | FAILED | FAILED |

The signed failure is reachable for n = -2, with i still zero. In the
unsigned failure, n = 5 gives i = 8 on exit and i = 9 on the next visit.
The log records rejection of the proposed [1,4) difference before the
base case finds the error. Clang 21 ASan+UBSan executions using inputs
from -2 through 1001 (converted to unsigned for the unsigned tests)
return zero on the safe fixtures and trap in reach_error on the twins.
LP64 ran directly. Direct i386 execution received SIGSYS, so the i386
sanitizer binaries ran under qemu-i386.

Follow-up issues: none for fixed positive strides with a header comparison.
