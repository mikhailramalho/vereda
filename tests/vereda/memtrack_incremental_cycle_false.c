// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --k-step 1
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --max-k-step 4 --k-step 1
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --unwind 4
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 4
// EXPECT: i = 1;
// EXPECT: root = NULL;
// EXPECT: ^FALSE_MEMTRACK$
// Only the early return on the second iteration drops the cycle.
#define DROP_ROOT
#include "memtrack_incremental_cycle.c"
