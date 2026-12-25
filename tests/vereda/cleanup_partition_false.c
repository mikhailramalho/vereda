// RUN: -m32 --k-induction --k-step 2 --max-k-step 7 --property=valid-memcleanup --force-malloc-success
// RUN: -m64 --k-induction --k-step 2 --max-k-step 7 --property=valid-memcleanup --force-malloc-success
// EXPECT: Checking remaining inputs outside \[0,
// EXPECT: ^FALSE_MEMCLEANUP$
// EXPECT-NOT: Proved by exhaustive input partitions
// The omitted value still needs a symbolic check after the private walks.
#define MISS_LAST
#include "cleanup_partition.c"
