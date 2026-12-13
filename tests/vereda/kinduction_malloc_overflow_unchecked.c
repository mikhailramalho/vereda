// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp --force-malloc-success=false
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp --force-malloc-success=false
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: a loop write whose base may be null or outside the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// No-overflow does not report null writes. Dropping that arm is unsound;
// UNKNOWN is required until the outside-memory transition is modeled exactly.
#define UNCHECKED
#include "kinduction_malloc_overflow_safe.c"
