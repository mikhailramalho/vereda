// RUN: --unwind 3 --multi-property -DEARLIER_FAILURE
// RUN: --unwind 3 --multi-property -DSIBLING_FAILURE
// RUN: --unwind 3 -DZERO_LENGTH
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Unwinding loop

// Pruning an impossible suffix must preserve earlier and sibling failures.
#include "infeasible_size_query.c"
