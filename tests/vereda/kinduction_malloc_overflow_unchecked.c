// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp --force-malloc-success=false
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp --force-malloc-success=false
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The overflow check must cover both allocation outcomes.
// This proof makes no claim about the validity of the writes.
#define UNCHECKED
#include "kinduction_malloc_overflow_safe.c"
