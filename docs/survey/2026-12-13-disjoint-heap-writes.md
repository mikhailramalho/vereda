# Keeping a stored pointer across a neighboring write

A loop can increment a counter in a heap record and write through a
pointer in the same record. Forgetting the entire record lost the
pointer even though the counter never touched it. The induction step
then had to consider writes anywhere.

For a simple integer store, follow constant offsets through every
call site. At the loop header, check that each range fits a single
heap object and misses every pointer slot used to locate a write.
Give each written byte independent data and provenance. An overlap
of even one byte invalidates the slot. Unresolved writes still widen
the write set. The new path excludes allocation, free, external
effects and initialization tracking.

Separately, loops with indirect stores can now try object membership
from the Andersen graph alone. Dominating stores can add targets.
Entry and preservation still check the proposal. Both the graph and
the slot search now truncate offset sums to the target pointer width.

## Local comparison

Wall seconds and peak RSS in MiB, one run per build and test with the
imported flags, 120 seconds and 8 GiB. Main used the tree of 726f490b7.
The previous draft was ad13f835a. Small differences are approximate.

| Test | Main | Previous draft | Revised |
| --- | ---: | ---: | ---: |
| kind_pointer_write_c_unchanged | 0.16 / 49 | 3.16 / 84 | 0.16 / 48 |
| pointer_write_heap_root_stored_fail | 0.15 / 47 | 4.20 / 88 | 0.15 / 47 |
| pointer_write_heap_root_load_fail | 0.15 / 47 | 1.43 / 70 | 0.16 / 47 |

The first still returns UNKNOWN. Both counterexamples remain FAILED.
The new safe test also checks that the inductive step has zero checks
left, down from one. Writing through an overlapping union member
produces FALSE_REACH at both widths.

Of 14 selected runs, three went from UNKNOWN on main to TRUE at
bound one. The store_through_top case took 15.42 s and 120 MiB
versus 87.07 s and 379 MiB. The other two were the two widths of
kinduction_pointer_object_interior_safe. No answer was lost.

Four runs still cost more without a new answer. Times below compare
main to the revised branch. The direct slot now gets an additional
object proposal and took 1.92 s versus 1.52 s in a separate comparison
with the previous draft. Both returned UNKNOWN.

| Test | Main s | Revised s | Main MiB | Revised MiB |
| --- | ---: | ---: | ---: | ---: |
| pointer_write_heap_root_callee_cond_entry_fail | 0.15 | 2.66 | 49 | 86 |
| kinduction_direct_slot_written_false (run 4) | 0.20 | 2.11 | 44 | 80 |
| kinduction_symbolic_links_unknown (run 2) | 0.19 | 1.66 | 45 | 64 |
| incremental-09 | 0.18 | 0.58 | 95 | 103 |

The 96 review runs matched the prior results. All 48 safe runs proved
TRUE. Two failing runs reported a counterexample and 46 stayed UNKNOWN.
The earlier 120 runs also matched, including five timeouts.

Remaining costs are tracked in #1782. See also #15.
