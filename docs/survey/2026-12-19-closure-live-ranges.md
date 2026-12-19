# Guarded numeric closure through integer freezes

The admission rule remains unchanged. Instrumenting three admitted numeric
rows found the same first unsupported instruction in every case: integer
`freeze` (Problem11_label12, Problem12_label12 and Problem15_label31).
The pass now preserves its operand fact, matching the encoder's total
bit-vector arithmetic semantics. Unknown operands remain unknown. This
also preserves symbolic copies through helpers. A freeze-only ablation
still fell back into induction on those three rows; the combined changes
proved all three through closure. These diagnostic probes are separate
from the final full before/after sample.

Once admitted, large reactive helpers retain comparison results and other SSA temporaries long after their
last use. Every unknown branch used to copy and charge all these entries.
The closure now computes backward SSA liveness and projects local facts
before forks, at loop headers, and before suspending a caller. Saved values
needed after a call remain live. Every phi operand is conservatively included
on every predecessor edge. Global memory is never discarded by this projection.

Arithmetic global cells and header phis also keep separate header summaries
for the unsigned intervals cut by constants in their direct integer guards.
Zero is always a boundary; nontrivial signed guards also contribute the
sign boundary. Incoming ranges crossing boundaries are split into
successors covering every region; the summary key records the region.
Widening is intersected with that region using an unsigned range hull,
so it cannot introduce values in another region. Exact modular differences
are still joined within each control-and-region tuple. This avoids losing
an unreachable numeric gap merely because a counter spans many concrete
values. Region splits retain the existing work limits and fall back safely
when their product grows too large.

Integer comparison and switch edges intersect the compared snapshot
with the allowed wrapped range, including signed predicates and inverse edges.
The restriction is translated to copies sharing its symbolic input and
modular offset, including globals and suspended callers. A load alone is
not evidence that its memory cell still equals the loaded value: only the
shared symbolic identity permits propagation. Overwriting a cell changes
that identity or its offset. Reusing a nondeterministic call site still
invalidates every surviving copy of its previous symbol.

All intersections and translations overapproximate concrete bit patterns.
An empty compared range makes an edge infeasible. All remaining edges
are explored or covered by a header summary, with the existing exact retry
and resource-limit fallback. Neither projection nor edge restriction changes
the proof obligation or introduces a bounded safety verdict.

Validation uses a fixed sample of 60 unreach-call rows, 30 expected TRUE
and 30 expected FALSE. It includes all listed psyco and RERS2018 rows;
the remaining slots are evenly spaced in TSV order within each expected
verdict in RERS2012. Both binaries receive each YAML's source, data model
and reachability property, k-induction, an eight-GiB address-space limit,
and a 120-second wall limit, with at most three sample verifiers at once.
Per-task verdicts and times are recorded in the review report.

The new C regressions cover a caller's value used after a helper returns,
phi-selected values, a reachable failure on the fourth iteration, and a
bounded guarded counter with a separate control variable, switch ranges,
a loaded snapshot followed by an overwrite, and a counter traversing two
million-value regions separated by an unreachable gap. Native Clang
ASan/UBSan runs use a deterministic alternating input implementation:
the safe programs exit zero and the failure cases exit through reach_error.
Two direct IR regressions check a frozen load copied through a helper
and a reachable error involving independent nondeterministic inputs.
Leak detection is disabled because the sandbox prevents LeakSanitizer's
process inspection.

## Measured coverage

The expected-TRUE half of the fixed sample improves from 11 to 20 proofs.
All nine additions use finite closure: Problem11_label12,
Problem12_label12, Problem12_label27, Problem12_label46,
Problem13_label20, Problem15_label31, Problem15_label55,
Problem16_label45 and Problem18_label59, all in RERS2012.
The three local-only psyco cases and the five large Problem07 cases
remain timeouts, as do Problem11_label47 and Problem14_label53.
Per-task before/after results and complete validation details are in the
uncommitted review report. These measurements do not extrapolate to the
797-row census.

Across all 60 rows, the final totals are 11 TRUE and 49 timeouts before,
20 TRUE and 40 timeouts after, with no verdict contradicting a YAML.
All 14 new regression runs pass. All 8,888 selected ctest cases completed
with no remaining failure; the existing native SC replay needed a local
280-second allowance instead of 240 seconds and passed in 272.83 seconds,
within the 295-second command cap. No tracked CI timeout changed.

Follow-up issues: none
