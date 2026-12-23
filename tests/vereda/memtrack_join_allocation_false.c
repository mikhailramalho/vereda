// RUN: -m32 --k-induction --property=valid-memsafety
// RUN: -m64 --k-induction --property=valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Replaying memtrack input
// EXPECT: ^FALSE_MEMTRACK$
// Another allocation can fail after the list is built. Replay must keep that choice symbolic.
#include "cleanup_join_allocation_false.c"
