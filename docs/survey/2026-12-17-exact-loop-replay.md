# Preserve summary replay and induction in exact loops (#1384)

The walker tries a summary before computing the exact unroll allowance.
A nested loop can still exceed the current bound, so the outer summary
has to wait until the nested transition can run in full. Spending the
extra rounds after a nested cut consumed the outer loop before its
summary could be retried. Keep the ordinary bound in that case.

Also keep the ordinary schedule when the loop introduces fresh symbols.
This gives induction a chance before adding further symbolic inputs.
Counting symbols in Terms includes fresh memory contents. The encoder
alone counts only part of that work. Requiring the continuation guard
to stay unchanged instead caused timeouts on pals because their checks
restrict paths over existing inputs.

The nondeterministic memory mutation again changed FAILED to SUCCESSFUL
at both widths. Both replay verdicts retained their suffix summary at
both widths. A separate eight-element version of summary_affine.c
reported one summary and no unrolling at bound one for each width.
The multi-property case github_1890_3 reached the division at line 17
and now runs as CORE with its original expectations.

Repeating the 65 tasks from the [initial comparison](2026-12-17-exact-loop-base.md)
with ten workers gave 32 successful minepumps, eight square FALSE_REACH
and 25 pals FALSE_REACH, all at bound one.

Follow-up issues: #1906 (cost of individual rounds).
