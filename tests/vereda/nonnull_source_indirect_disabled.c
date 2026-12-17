// RUN: --ub-pointer-check=false
// RUN: --property=unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: null pointer passed as argument
#include "nonnull_source_indirect_false.c"
