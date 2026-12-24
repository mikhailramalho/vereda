// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops --folded-term-budget 0
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops --folded-term-budget 0
// EXPECT: Checking bound k = 2$
// EXPECT: ^FALSE_REACH$
// Without the growth allowance, both paths keep the scheduled cuts.
#include "incremental_competing_inner_false.c"
