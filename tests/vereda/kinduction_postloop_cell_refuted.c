// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp -DBAD_ENTRY
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp -DBAD_ENTRY
// EXPECT: Dropped loop invariant candidate .*refuted by induction check
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include "kinduction_postloop_cell_false.c"
