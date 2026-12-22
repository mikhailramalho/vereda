// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// The second iteration writes past the previous allocation.
#define BAD
#include "kinduction_history_extent.c"
