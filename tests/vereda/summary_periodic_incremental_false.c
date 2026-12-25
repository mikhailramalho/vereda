// RUN: --incremental-bmc --multi-property --max-k-step 6
// EXPECT: Summarised
// EXPECT: x = 100;
// EXPECT: ^VERIFICATION FAILED$
#include "../esbmc/multi_property_incremental_final_verdict_unknown.c"
