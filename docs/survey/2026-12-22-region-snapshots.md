# Separate writer histories for symbolic regions

Each disjoint region can use snapshots when its estimated number of symbolic
comparisons exceeds the encoding cost. Keep only the active writing threads
in each history, sorted by thread number. An unknown alias still follows
the existing conservative partition.

The direct SC probe used four independent regions, each with 64 symbolic
eight-byte read-modify-write instructions on one thread. In three paired
runs median encoding took 143 ms on 76baac707, 147 ms with the local cursor
from #2473 integrated and 16 ms with separate histories. The updated clock
test checks both satisfiability of the expected old values and exclusion
of every mismatch in two regions. Both the #2473 branch and its integration
with main passed that test with the change applied.

Follow-up issues: none.
