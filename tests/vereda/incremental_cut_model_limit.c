// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 30 --folded-term-budget 64
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 30 --folded-term-budget 64
// EXPECT: Replaying inputs at a competing loop cut
// EXPECT: Checking bound k = 30$
// EXPECT: ^VERIFICATION UNKNOWN
// An incomplete replay still needs the normal symbolic walk.
#include "incremental_cut_model_false.c"
