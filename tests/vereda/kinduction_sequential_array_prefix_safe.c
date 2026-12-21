// RUN: -m32 --incremental-bmc --k-induction --no-summarize-array-loops --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --no-summarize-array-loops --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate written prefix
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
// Reuse the parity program, requiring induction rather than a base summary.
#define REQUIRE_PREFIX_INDUCTION
#include "kinduction_sequential_array_summary_safe.c"
