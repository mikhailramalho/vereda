// RUN: --ub-pointer-check=false
// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: null pointer passed as argument
#include "nonnull_source_indirect_false.c"
