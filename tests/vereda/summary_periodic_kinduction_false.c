// RUN: --k-induction --multi-property --max-k-step 5
// EXPECT: Summarised
// EXPECT: x = 100;
// EXPECT: ^VERIFICATION FAILED$
#include "../esbmc/multi_property_kinduction_exhausted_k_undecided.c"
