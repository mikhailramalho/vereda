# Retire the scalar loop admission check (#1782)

## Earlier results

The [safety induction comparison](2026-12-13-arbitrary-loop-headers.md)
for #1798 recorded 93 step refusals before shared havoc and 33 after
it across 706 rows. The branch gained ten proofs and one counterexample
without losing an answer in that sample. The comparison included #1797.

Safety induction takes the union of possible writes across the loop
and its callees. Unknown destinations widen that union to all mutable
storage. #1841 extended this to ranking and candidate transitions
(#1813), and #1966 moved bounded termination tails to the same builder.
#2020 unified scalar provenance analysis. #2059 removed the unresolved
field write refusal on ni_660x, which still timed out in that comparison.

## Cleanup

#1966 removed the last production call to `Memory::loopScalarObjects`.
Only a unit test still requested its read-only scalar plans. Retire
the planner and the expectations that pointer-bearing objects, unknown
sizes and unresolved roots must be rejected. The shared implementation
can give written bytes fresh data, provenance and initialization flags.

The deep choice test now calls `Memory::havocHeader` at both widths.
A single satisfying assignment must change all 300 possible targets.
A separate query must prove that an unrelated object keeps its value.
Existing tests exercise pointer-bearing destinations, initialization
changes and widening when a speculative slot can be overwritten.

Against 891a4e390 the 162 configurations of `kinduction_havoc_*`,
`kinduction_choice_range_*` and `kinduction_private_fields` agreed
individually. Both builds returned 82 SUCCESSFUL and 80 FAILED.
The cleanup changes no production decisions.

Follow-up issues: none
