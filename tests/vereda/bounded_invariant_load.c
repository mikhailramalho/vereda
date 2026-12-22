// RUN: --unwind 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: --unwindsetname main:0:1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT-NOT: Invariant global loads exclude
// EXPECT: unwinding assertion loop 0
// EXPECT: ^VERIFICATION FAILED$
#include "kinduction_invariant_load.c"
