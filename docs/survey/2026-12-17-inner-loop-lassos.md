# Inner-loop lassos after outer re-entry (#1865)

All fourteen failing configurations from #1842 reach an inner loop with
a zero step on a later outer iteration. The exact bounded prefix supplies
a witness for that entry, including the earlier inner exit. Once inside,
two visits to the header with equal phis and audited memory give a cycle.
The outer loop stays suspended throughout that cycle. No invariant over
all outer iterations is required for this existential property.

The walker keeps one frame across many entries. It discards the leaf's
snapshots and diagnostic comparisons at iteration zero because the
enclosing SSA live-ins can change on re-entry. Within an activation they
stay fixed. A checkpoint resumed at a later iteration keeps the earlier
visits and still ignores the duplicate visit to the cut header. The
terminating regression revisits x = 3 with alternating steps 2 and 1.
The ranking proof on main handles that case directly. A nonlinear twin
with steps 2, 3 and 7 requires the repeated-state check to run and pass.

After integration with #1995, both the ordinary walk and overflow-checked
replay consider every top-level header as well as nested leaves. Each
top-level loop keeps its own history across completed child iterations.
Replay tests progress separately at each eligible header. A bounded outer
counter says nothing about progress inside it.
Matching signext and zeroext on integer nondeterministic results describe
ABI extension and leave every value of the IR width available. The input
audit still rejects additional promises such as range.

## Measurement before integration with main

I ran every RUN line of ranking_select_reset_{false,safe} and
ranking_relational_reentry_{false,safe} in sequence with Release builds
of 9fdca4d2b and this change, using LLVM 23.1.6. Each run
used its original 32- or 64-bit model and maximum bound four. Total wall
time including the front end was 4.28 s and 4.46 s respectively in one
pass. These timings are descriptive only.

| Verdict | Base | With leaf lassos |
| --- | ---: | ---: |
| FALSE_TERMINATION | 0 | 14 |
| TRUE | 8 | 8 |
| UNKNOWN | 20 | 6 |

Outside this matrix, explicit_nested_cycle.ll from #1790 also gains a
FALSE_TERMINATION witness at its existing bound one. The full suite also
exposed six more witnesses at bound two across both widths for an
unrestricted inner stutter, a later zero step and a wrapped byte step.

The six unknowns in that comparison were the terminating relational
twins. Subsequent changes on main include relational entry proofs
(#2024) and outer-header witnesses for explicit_nested_cycle.ll (#1995).
Follow-up issues: #1714.
