# One clock layout for thread ties and mutex sections

Main breaks equal SC step ranks by appending the thread id below the rank
(#2089), and #2096 gives each instruction of a proved mutex section a fixed
subposition in disjoint per-thread ranges. Both are one layout. A clock is
a step rank above a slot. Each thread owns a contiguous slot range, ordered
by thread id, and the instructions of a section take consecutive slots of
it. Without sections each thread has one slot, which is main's layout.
`precedes` compares the rank bits and orders equal ranks by thread. That
agrees with the full clock order, since the ranges are ordered by thread.

Local steps now share the clock of their next observation. The section
search required the lock call's marker to be the only event before the
acquisition at its clock, so after the merge a lock preceded by local
arithmetic never formed a section. The search now accepts any local
markers there; they already share the step's first clock.

Gap declarations, ILP32 at unwind three:

| Task | Main | #2096 | Merge without the search fix | Merge |
| --- | --- | --- | --- | --- |
| stateful01-1 | 38 | 37 | 26 | 26 |
| stack-2 | 130 | 58 | 130 | 22 |

Median wall seconds of three runs, one CPU each, alternating order:

| Task | Main | #2096 | Merge |
| --- | --- | --- | --- |
| sc_shared_heap_forward_safe | 2.00 | 13.64 | 2.16 |
| sc_shared_heap_forward_false | 1.90 | 2.14 | 1.62 |
| sc_shared_local_alias_heap_safe, ILP32 | 1.56 | 1.75 | 1.71 |
| sc_shared_local_alias_heap_safe, LP64 | 2.14 | 3.39 | 1.92 |
| stateful01-1 | 0.30 | 0.33 | 0.31 |
| stateful01-2 | 0.47 | 0.38 | 0.38 |
| stack-1 | 14.74 | 17.70 | 12.61 |
| stack-2 | 8.26 | 9.79 | 10.28 |

Verdicts agree throughout. On stack-2 the walk's final admission query
takes about two seconds longer with sections than without them; padding
the clocks of the sectionless encoding by four bits does not reproduce it,
so the cost comes from the sections, not from the wider slots.

Follow-up issues: none
