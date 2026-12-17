// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT: Proved by k-induction at bound 1
// With summaries enabled, the preceding writer can discharge its frame
// before the step needs a written prefix. Keep the same stress case live.
#include "kinduction_pointwise_p11_safe.c"
