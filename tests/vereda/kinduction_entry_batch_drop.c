// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: Dropped unsigned entry bound on (left|right)\n\[INFO\] Dropped unsigned entry bound on (?!\1)(left|right)
// EXPECT: ^VERIFICATION UNKNOWN:
// The base needs two iterations; one step model refutes both bounds.
#include "kinduction_entry_batch_false.c"
