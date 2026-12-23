// RUN: -m32 --incremental-bmc --max-k-step 4 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --max-k-step 4 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 4$
// EXPECT-NOT: Candidate input
// EXPECT-NOT: VERIFICATION FAILED
#include "float_candidates_fold_false.c"
