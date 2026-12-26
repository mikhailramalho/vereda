# Share the loop write scan

The arbitrary header, the bounded transition and exact replay now
traverse one definition of the loop's call closure. Record all call sites
even after visiting the callee body. The reverse index also serves the
transition's cycle check and resolves formal and foreign roots without
rebuilding the map or searching unrelated calls. The write scan dispatches
stores, atomics, memory intrinsics, local allocations, other calls and
unclassified effects for both kinds of proof.

The proof obligations still differ. The header can forget all memory
when an address cannot be resolved. A points-to graph is optional and
can refine this only with a complete answer. The transition needs
concrete or checkable destinations, including exposed roots, and
refuses unsupported cases. Only the header tracks generation sites and
provenance effects. Each client computes its own result on request.

A helper visited before its second caller must still contribute both
actuals for an atomic update, compare-exchange, memset and a volatile
store. The test checks both header modes and the transition. A second
test adds an unresolved destination and checks that the unassisted
header retains the unknown effect.

## Measurements

On ab797da6b and this change, Clang 23 at -O1, five alternating runs
of the deep IR test on one shared CPU gave median wall times of 3.93
and 3.76 s and median peak RSS of 317012 and 317596 KiB. That test also
runs other analyses. The ranges overlap and show no clear speed change.

All 391 targeted CTest cases passed. The expanded callee unit also passed
separately. For each of the eleven pinned writes.cpp mutations, I compiled
the mutated translation unit separately and relinked the verifier. Every
negative control still failed on both runs before mutation and returned
SUCCESSFUL after removal of its guard.

Follow-up issues: none.
