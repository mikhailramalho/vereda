// RUN: --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: --incremental-bmc --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "kinduction_invariant_load.c"
