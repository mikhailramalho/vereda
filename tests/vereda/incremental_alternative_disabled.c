// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 32 --folded-term-budget 0
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 32 --folded-term-budget 0
// EXPECT: Checking bound k = 2$
// EXPECT: ^FALSE_REACH$
// A disabled allowance leaves the ordinary schedule in place.
#include "incremental_split_loop_false.c"
