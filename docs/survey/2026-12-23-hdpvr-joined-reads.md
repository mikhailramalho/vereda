# Reads through joined lambda arrays on hdpvr

The LP64 unreach-call run on ldv-challenges/linux-3.14_linux-usb-dev_drivers-media-usb-hdpvr-hdpvr.cil.i stalls at the first base claim, reach_error in ldv_assert_linux_usb_dev__unincremented_counter_decrement at line 11402. The two earlier backend calls complete during the walk. I used vereda-wrapper.py with --arch 64, unreach-call.prp, --incremental-bmc --k-induction --max-k-step 1 and VEREDA_TRACE_QUERIES=1. The 150 s measurement cutoff and 12 GiB address-space limit applied only to the local benchmark processes.

For diagnostics I captured the backend assertions and both assumptions immediately before the third base query. An all-claims dump would change layout handling. On 945301fb6 there were 15,658 assertions including 8,420 copy provenance equations and 3,184 copy data equations. The assumptions do not mention these copy arrays. They still contain 4,210 stores and 496 selects and remain byte-identical after this change.

Forwarding only reads proved disjoint from a copy saved just 56 equations. Reducing every store above a lambda removed all 11,604 equations but expanded even ordinary single-lambda store chains. The first version of #2556 stopped when one definition suffices. It retains the existing common-writer and havoc paths. Otherwise a read through a choice selects the two scalar arm values under the original condition. A store supplies its value exactly when its index equals the read index. Memoizing each array/index pair shares repeated subgraphs. The ordinary fallback still adds the full preservation equations wherever the existing folding guard stops descent.

The third query in that version had 5,022 assertions, including 772 provenance equations and 196 data equations. Both timed runs used uninstrumented builds with the normal query trace. The walk went from 4.27 s and 522 MB to 4.84 s and 541 MB.

At 150 s both runs were still solving the same claim. Peak process RSS fell from 5,235,996 to 4,515,228 KiB (4.99 to 4.31 GiB, 14%). There was no new verdict. The lambda dependency test checks that a nested choice avoids extra definitions and that solver equivalence survives a rollback. All 182 paired Vereda regression cases for copies, havoc, array choices, range writes and lambdas kept their expected results, including two SMT dump checks.

## Constant reads on 32_floppy

CI measured 18.70 to 29.56 seconds solving the first 32_floppy configuration. Locally, the only new reductions there were eight constant indices for each of two copy arrays and their provenance arrays. Substituting the definitions inside the claim changes solver work even though the constant-index path already caches its reads. Keep those reads native after the existing reductions. Limit the new transformation to symbolic indices.

| Solver seconds | 945301fb6 | 650cc6786 | Symbolic only |
| --- | ---: | ---: | ---: |
| 32_floppy | 54.89 | 82.56 | 36.04 |
| 32_floppy run 2 | 72.83 | 70.73 | 51.51 |

All six runs found the expected failure. Machine load varied. The k=1 SMT dumps for both configurations now match 945301fb6 byte for byte. The lambda dependency test compares a constant read against the symbolic result at that index, and all 182 controls still matched.

The revised hdpvr query has 10,998 assertions including 3,760 copy provenance and 3,184 copy data equations. Both assumptions still match the baseline. Peak RSS at 150 s was 5,065,268 KiB (4.83 GiB), a smaller difference of 3.3% against 945301fb6. The walk took 4.04 s at 519 MB. There is still no verdict, and a single timed RSS comparison cannot establish a stable memory gain.

Follow-up issues: none
