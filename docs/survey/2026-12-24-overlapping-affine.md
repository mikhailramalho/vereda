# Overlapping equalities from sampled induction models

The original [sampled affine pass](2026-12-24-sampled-affine.md) paired
changed equations once. Three registers that moved together could give
`x - y = 0` while losing the additional relation `y + z = 255`.

Use each matched singleton as the next pivot for the same absolute
change. A run of n matching singleton changes now gives n - 1 links
by subtracting equal changes and adding opposite ones. Each coordinate
starts in a single row and can appear in at most two links. On later
rounds a composite row can only be consumed once, so the total number
of terms stays linear. Allow room for twice the number of coordinates
when choosing the width for sums. Each refining round still decreases
the number of rows.

This proposal generator remains incomplete. It can lose relations when
composite rows also need to overlap. As before, the normal initiation
and preservation checks must accept a candidate before it can establish
safety.

## Measurements

Compared Release binaries based on 1b2a7ea39 using LLVM 23.1.6 and
sv-benchmarks eb5dbd4c217. Used unreach-call with incremental BMC and
k-induction. Times below include shared-machine contention.

The new mixed-width nonlinear regression went from UNKNOWN at k = 1
to proved at k = 1 on both ILP32 and LP64. It gains two equalities.
An independent enumeration checked all 256 possible low bytes of the
input for each of the 256 states satisfying both relations. The unsafe
twin still failed on both architectures. Inputs 237 and 0 break the sum
in the second update.

On both widths, diagonal and client_server still proved at k = 1.
Heap and h_Vending remained UNKNOWN at that depth. All three unsafe
controls from the earlier survey retained their counterexamples at
k = 5, 7 and 19. LP64 verifier time for at.7.prop1-func-interl was
0.57 s on main and 0.59 s here.

Repeated the previous survey's 47-file LP64 sample at k = 1 with six
workers and a 30 s external measurement limit. Both proved 9 tasks and
gave UNKNOWN on 35 more. Both timed out on cal213 and
leader_election.3.prop1-func-interl. Main timed out on cal190, where
the new run finished near the limit with UNKNOWN. There were no new
hardware proofs. For the 44 pairs that finished on both builds the
median wall-time ratio was 0.999.

Rechecked the largest initial slowdowns with three paired reruns
per input. Median wall time in seconds for cal143 changed from 12.77
to 12.96, cal167 from 11.66 to 10.96, pgm_protocol.6.prop1-back-serstep
from 13.47 to 12.35 and cambridge.6.prop2-back-serstep from 5.73 to
6.13. These measurements address proposal cost at k = 1 only.

Follow-up issues: none.
