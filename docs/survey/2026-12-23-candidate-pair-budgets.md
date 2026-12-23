# Spend candidate budgets on compatible updates

The register projection search tried every pair of different widths. A
projection needs an update shared with the other register on the same
backedge. Index those sources, including merge routes and conditional arms,
then visit potential partners in header order. Keep the existing 4096
attempt and 64 proposal limits for dense matches. For finite cell relations,
apply the eight-cell limit per integer type. Count only live, varying PHIs
at the header. Keep singleton global cells in the writer count. Initiation
and preservation still check every proposal.

Compared with 7da19ffa1 on this host using unreach-call, incremental BMC
and k-induction. Pad induction_update_field with pairs of independent live
32/64-bit registers, and kinduction_pump_relation_safe with extra live
64-bit globals updated to zero or two. Times and peak MB are medians of
three alternating runs, with maximum k of one for the projection and seven
for the pump.

| Extra pairs or globals | Main | Change | Seconds | Peak MB |
| --- | --- | --- | --- | --- |
| 44 pairs | TRUE | TRUE | .062 → .052 | 45 → 45 |
| 45 pairs | UNKNOWN | TRUE | .045 → .041 | 45 → 44 |
| 100 pairs | UNKNOWN | TRUE | .099 → .106 | 47 → 47 |
| 6 globals | TRUE | TRUE | .050 → .049 | 45 → 46 |
| 7 globals | UNKNOWN | TRUE | .226 → .060 | 47 → 45 |
| 16 globals | UNKNOWN | TRUE | .397 → .060 | 49 → 45 |

Incrementing the projection by one (maximum k of two) or reversing the
pump shutoff condition gave FALSE on both builds in all six cases. Extra
proposals can cost time on refutation. The largest pump twin went from
.048 to .081 seconds. On ILP32 ECA label00 with maximum k of one, problems
10 and 14 passed on both builds (0.99 to 0.94 and 6.52 to 7.18 seconds).
Problems 05 and 11 exhausted 25 seconds on both.

Follow-up issues: none.
