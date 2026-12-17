// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
#include "kinduction_entry_decrease.c"
