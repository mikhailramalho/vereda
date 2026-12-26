// RUN: -m32 --property-file %S/properties/valid-memcleanup.prp --k-induction --max-k-step 2
// RUN: -m64 --property-file %S/properties/valid-memcleanup.prp --k-induction --max-k-step 2
// RUN: -m32 --property valid-free --k-induction --max-k-step 2
// RUN: -m64 --property valid-free --k-induction --max-k-step 2
// EXPECT: Summarised
// EXPECT: Proved by base case \(complete unwinding\) at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "kinduction_memory_fixed_safe.c"
