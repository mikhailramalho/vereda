# Exact equality for sparsely written global tables

Review of PR #1750 exposed a lost answer on a 256 KiB table. An
unsigned counter selects the next byte to increment. Byte 300 reaches
one before the counter can repeat. The original PR read all 262,144 bytes
at each header and timed out at 120 seconds on the 64-bit reproduction.
Main d7e67cdc proved termination.

## Equality over the intervening writes

The address audit still requires a complete set of initialized global
roots, proven alignment and a bound for every possible indexed access.
It now distinguishes a variable access from a constant access that happens
to cover its allocation. The distinction changes how the walker represents
equality.

For a loop with variable stores, keep persistent header snapshots. Record
each executed variable store's guard, symbolic pointer and width in the
current interval of every enclosing candidate activation that includes
that store. Calls suspend the caller with this history, and checkpoints
retain it. For a summarized callee the representative index cannot cover
the summary, so the interval includes the whole audited object. Constant
stores retain their fixed byte set.

Consider two reached headers on one model of the path constraints. For
each byte of each object, either it was written between the headers or
it was untouched. An untouched byte retains its contents and initialization
status, since the audit excludes lifetime changes and other effects. Each
written byte belongs to a fixed store or to a recorded store whose guard
is true and whose pointer evaluates to its actual destination. Comparing
the two endpoints at these addresses covers every possible difference.
Conversely, equal objects satisfy all of the comparisons. This gives
extensional equality even when symbolic indices alias or successive
writes undo each other. Comparing the intermediate values would wrongly
reject a cycle that restores the object.

An earlier visit with unequal header registers or unequal fixed bytes
cannot match. The walker checks these first, then compares the remaining
memory on copies of the persistent snapshots. Both the checked-arithmetic
candidate query and the ordinary cycle query disjoin earlier visits.
A true disjunct settles the query for this visit. This matters for a
two-dimensional signed-index example where the checked walk can visit
many copies of an already established cycle.

There is no size cutoff. In the large-table examples, distinct counter
values rule out every pair before any comparison of table bytes. Keeping
history costs space per visit and write. If the register comparison
remains symbolic, many pairs and long intervals may still need checking.

## Review checks

Five alternating pairs per width and table gave TRUE for all 30 pairs.
The median elapsed time ratios against main were 0.93 and 0.99 for
big7_t, 1.18 and 0.91 for big8_t, and 0.97 and 0.97 for big9_t, in
32-bit then 64-bit order. The largest individual ratio was 1.94.
All 18 callee, mixed-width, two-dimensional, nondeterministic and
adjacent-object probe verdicts matched the original PR.

Follow-up issues: share comparisons across long symbolic intervals and represent summarized writes by their exact range.
