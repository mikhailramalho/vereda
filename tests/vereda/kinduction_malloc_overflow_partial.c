// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp --force-malloc-success=false
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp --force-malloc-success=false
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: a loop write whose base may be null or outside the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A non-null check on only one incoming path does not justify the step.
#define PARTIAL
#include "kinduction_malloc_overflow_safe.c"
