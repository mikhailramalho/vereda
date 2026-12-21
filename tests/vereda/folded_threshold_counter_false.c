// RUN: --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Dropped loop invariant candidate
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#define REVERSED_THRESHOLD
#include "folded_threshold_counter.h"
