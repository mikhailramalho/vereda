# Reads through joined lambda arrays on hdpvr

The LP64 unreach-call run on ldv-challenges/linux-3.14_linux-usb-dev_drivers-media-usb-hdpvr-hdpvr.cil.i stalls at the first base claim, reach_error in ldv_assert_linux_usb_dev__unincremented_counter_decrement at line 11402. The two earlier backend calls complete during the walk. I used vereda-wrapper.py with --arch 64, unreach-call.prp, --incremental-bmc --k-induction --max-k-step 1 and VEREDA_TRACE_QUERIES=1. The 150 s measurement cutoff and 12 GiB address-space limit applied only to the local benchmark processes.

For diagnostics I captured the backend assertions and both assumptions immediately before the third base query. An all-claims dump would change layout handling. On 945301fb6 there were 15,658 assertions including 8,420 copy provenance equations and 3,184 copy data equations. The assumptions do not mention these copy arrays. They still contain 4,210 stores and 496 selects and remain byte-identical after this change.

Forwarding only reads proved disjoint from a copy saved just 56 equations. Reducing every store above a lambda removed all 11,604 equations but expanded even ordinary single-lambda store chains. The implemented version stops when one definition suffices. It retains the existing common-writer and havoc paths. Otherwise a read through a choice selects the two scalar arm values under the original condition. A store supplies its value exactly when its index equals the read index. Memoizing each array/index pair shares repeated subgraphs. The ordinary fallback still adds the full preservation equations wherever the existing folding guard stops descent.

The third query now has 5,022 assertions, including 772 provenance equations and 196 data equations. Both timed runs used uninstrumented builds with the normal query trace. The walk went from 4.27 s and 522 MB to 4.84 s and 541 MB.

At 150 s both runs were still solving the same claim. Peak process RSS fell from 5,235,996 to 4,515,228 KiB (4.99 to 4.31 GiB, 14%). There was no new verdict. The lambda dependency test checks that a nested choice avoids extra definitions and that solver equivalence survives a rollback. All 182 paired Vereda regression cases for copies, havoc, array choices, range writes and lambdas kept their expected results, including two SMT dump checks.

Follow-up issues: none
