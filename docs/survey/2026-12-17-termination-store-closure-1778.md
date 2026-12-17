# Whole-pointer stores in termination certificates (#1778)

A load from a fixed slot can see the value at the cut or the value of
any intervening store. This also covers conditional stores and stores
earlier in the same iteration. Reuse the shared header write analysis
when its entire effect on existing storage consists of whole-pointer
assignments to fixed global slots. The memory stage rejects partial
overlaps, ambiguous projections and a fresh allocation in a slot being
read. Allocations outside the read set remain covered by header havoc.

Add every possible value to the existing closure and every corresponding
edge to the progress graph. Omitting the guard can add spurious cycles,
so a failing proof still leaves the unwind obligation in place. Exposure
of a global does not add a writer under this complete effect analysis.
Other slots still require equality after havoc. For non-null pointers,
check the stored object tag on every byte, even when only the first tag
participates in ordinary load decoding.

A loop can be entered with different memory, even after a failed proof.
Cache its IR write inventory and bind it again for each cut. Recompute
the graph because a later entry can add or remove a cycle.

## Checks

At unwind two the guarded forward update and the variant with a separate
allocation slot improved from UNKNOWN to TRUE at 32 and 64 bits relative
to 1ae21e21d. A possible cycle and an update with a fresh allocation
stayed UNKNOWN. Both negative tests delay the update until the third node.
The memory unit also checks mixed byte tags and partial overlaps.

I also compared all 10 C files in ntdrivers-simplified and all 19
preprocessed files in termination-memory-linkedlists at ILP32, termination,
unwind three. Every driver stayed TRUE and every linked-list task stayed
UNKNOWN. Wall times varied with concurrent tests. Alternating the order
of the binaries by input and repetition, median total CPU seconds over
three runs including the front end went from 1.84 to 1.82 for the drivers
and from 3.38 to 3.40 for the linked-list tasks.

Follow-up issues: #2047 (successor facts for fresh allocation sites).
