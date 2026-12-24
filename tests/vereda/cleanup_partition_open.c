// RUN: -m32 --k-induction --k-step 2 --max-k-step 3 --property=valid-memcleanup --force-malloc-success
// RUN: -m64 --k-induction --k-step 2 --max-k-step 3 --property=valid-memcleanup --force-malloc-success
// EXPECT: Covered input partitions at bound 3
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: Proved by exhaustive input partitions
// The remainder still has an open loop cut at this bound.
#include "cleanup_partition.c"
