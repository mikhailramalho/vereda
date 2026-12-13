// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp --force-malloc-success=false
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp --force-malloc-success=false
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Only one path checks for null. The property covers signed overflow
// in the arithmetic even when the allocation fails.
#define PARTIAL
#include "kinduction_malloc_overflow_safe.c"
