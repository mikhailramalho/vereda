// RUN: -m32 --k-induction --property=valid-memsafety
// RUN: -m64 --k-induction --property=valid-memsafety
// EXPECT: Replaying memtrack input 2
// EXPECT: keep = 19;
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_MEMTRACK$
// Only the count is fixed at the first join. The later input must stay symbolic.
#include "cleanup_join_symbolic_false.c"
