# Recognize terminal allocation failures through disjoint fields

## Cause

On 9399bb7f2 all 12 uthash termination rows in the gap list already
prove TRUE. The 22 reachability rows time out in the inductive solver.
JEN test1-1 spends 34% of sampled cycles in CaDiCaL propagation in
an eight-second run. The base dump at one has two symbols, an unused
initial pointer and a malloc success Boolean. Its open cut is precisely
the latter. The step after that cut reads an arbitrary table.
A diagnostic with all allocations succeeding finished both JEN test1-1
and JEN test4-2 in 0.5 seconds by completing the concrete base at one.

In the IR an allocation goes into a field of a heap record. The code
then stores an integer signature to another field, reloads the record
pointer through the enclosing object and checks the saved pointer for
null. The [existing failure-exits analysis](2026-12-03-malloc-failure-exits.md)
conservatively stops at the intervening accesses. Omitting failures in
general would hide reachable errors.

## Proof

Only consider sequential unreach-call base walks and a branch in the
allocation block testing a later pointer load against null. The failure
edge must already satisfy the walker's terminal-exit predicate. Each
memory access must resolve to a concrete, in-bounds heap range with
ordinary byte storage. Address arithmetic must be constant relative
to an existing binding or an earlier pointer load. Pre-allocation
values can be read on a snapshot only for slots untouched by preceding
writes, with stable pointer provenance across allocation.

Permit simple stores of the allocation result or an integer constant.
Reject all overlapping writes and every other read of a written range.
The pointer test must reload the result from the exact saved slot.
No calls, additional comparisons or other operations besides address
calculation and the listed loads and stores intervene. On failure the
tested pointer is therefore null and no error can be reached before
termination. The usual size and calloc overflow checks remain in place.
No flags, cut policy or induction hypotheses changed.

The new positive test requires zero symbolic choices. The false twins
test a different field or overwrite the saved pointer through a union.
The latter write covers a whole pointer on ILP32 and only part of it
on LP64. Both must preserve the failure branch.

## Measurements

Release builds with LLVM 23.1.6. All original gap inputs used the
ILP32 wrapper with incremental BMC and k-induction, two logical CPUs,
a 60-second wall limit and a 6 GiB address-space cap. Wall time is
summed across each group. Peak RSS includes unfinished steps. A bound
counts once the base case has either completed the proof or returned
an open cut. A query still in the inductive solver does not establish
an inductive proof.

| Group | Build | TRUE | Timeout | Completed base | Peak MiB | Total s |
| --- | --- | ---: | ---: | --- | --- | ---: |
| termination test9 | Main | 12 | 0 | 501–1001 | 80–94 | 12.80 |
| termination test9 | Patch | 12 | 0 | 501–1001 | 80–92 | 12.00 |
| reachability test1 | Main | 0 | 4 | 1 | 822–840 | 240.77 |
| reachability test1 | Patch | 4 | 0 | 1 | 49–50 | 1.60 |
| reachability test4 | Main | 0 | 6 | 1 | 1335–1415 | 361.04 |
| reachability test4 | Patch | 6 | 0 | 1 | 50–51 | 2.40 |
| reachability test9 | Main | 0 | 12 | 3 | 976–1391 | 722.01 |
| reachability test9 | Patch | 0 | 12 | 123–203 | 581–879 | 722.30 |

No wrong or UNKNOWN answers. All ten new proofs are complete base
cases at one. Test9 still times out solving an inductive query.
The exact prefix now finishes insertion at one and advances further
through the lookup loop before the solver blocks. Neither run includes
#2443, which changes the no-overflow proof in the IR stage.

All six dedicated runs passed. The broader k-induction, allocation,
heap and reachability selection passed 2102 tests with 67 skips and
zero failures in 105.57 seconds.

Follow-up issues: none.
