# Keep shared branch conditions when projecting stored pointers

On 105a88515 an opaque call could change a local even on the branch where
its only pointer to that local was null. The 16-node provenance budget
counted every node of the predicate controlling the pointer. Above the
limit, an unconditional edge let the call overwrite both targets.

For a choice between constant object IDs, projecting onto a target visits
the selector and its arms. It reuses each condition directly. Count only
the distinct selector nodes and IDs for this case, caching eligibility
within one pointer walk. Both known bytes and provenance arrays use the
same rule. Exact leak queries, selector-free opaque call summaries, and
the fallback for expensive projections stay unchanged.

## Local controls

For each provenance size below, the direct test checks both 32- and
64-bit objects in known bytes and separate arrays. A change must be
possible with the pointer and impossible without it.

| Distinct nodes | Main allows a write without a pointer | Patch |
|---|---|---|
| 15, 16 | no | no |
| 17, 128, 1,024 | yes | no |

In three alternating runs of these 20 controls, median wall time was
80 ms on main and 70 ms with the patch. Peak RSS medians were 20,416
and 19,564 KiB. The new C regression changed from FAILED to SUCCESSFUL
at both widths. Reversing the guard still exposed a feasible write.

Directly comparing every large provenance to a target instead was too
expensive. The 65,536-store array in memory_provenance_candidates hit
its 60 s timeout. Repeated opaque calls in esbmc/34_llvm_01 took 22 s
and 1,279 MB versus 1.02 s and 154 MB on main. With the structural
check the array control passed in 0.65 s and the repeated-call case took
0.90 s and 153 MB. The focused suite had 560 passes and 41 skips.

Follow-up issues: none.
