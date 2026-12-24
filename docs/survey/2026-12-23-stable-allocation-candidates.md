# Check finite heap pointer sets at loop headers

The 2LS competition paper (TACAS 2020, PDF pp. 380–382) combines
allocation-site points-to information with numeric properties of heap
objects. For allocations dominating a loop, Vereda already has the
concrete SSA results and preserves unmodified fields in its step
snapshot. Use these results to propose a finite set per pointer PHI,
including global bases in its points-to hints. Zero-offset hints suffice
for this experiment. A traversal through loaded links can now retain
the numeric contents of the objects it visits.

The hints need not be complete. Entry and preservation check actual
pointer equality, and the existing step retries after candidate rejection.
The allocation result itself can be null. Adding an independent null
alternative in the first prototype prevented the cyclic traversal proof
even after both allocations had been checked. No proposal implies
liveness, acyclicity or distinct addresses. The source witness exporter
already declines sets containing addresses it cannot spell.

A call executed in the loop cannot stand for every prior generation.
Such a proposal would need a predicate over all relevant instances,
including rules for field updates and release through aliases. This
experiment restricts the new alternatives to results defined outside
the loop in the same function and dominating its header.

## Measurements

Against d7eaa8201, with unreach-call, k-induction and a measurement
maximum of six, the two-node cycle with a delayed numeric check changed
from UNKNOWN to a proof at one on both widths. Single runs took 1.21 to
0.20 seconds at 32 bits and 1.10 to 0.79 at 64 bits. Replacing a pointer
after free, inserting a fresh node, and mutating the payload through
another pointer all retained FAILED on both widths. The replacement
test drops the old allocation candidate before finding the violation.

The first ten unreach-call YAML files in sorted order in each of
heap-data, list-simple, heap-manipulation and forester-heap produced the
same outcomes on main and the prototype. With the declared data model,
maximum k of four, 12 seconds and 3 GiB per run, 11 succeeded, nine
failed, four were unknown and 16 gave no verdict. No gain was measured
on this sample. These limits apply only to the experiment.

Follow-up issues: none
