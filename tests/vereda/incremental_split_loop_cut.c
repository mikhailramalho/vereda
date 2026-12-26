// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 3
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 3
// EXPECT: Checking bound k = 3$
// EXPECT: ^VERIFICATION UNKNOWN
// The loop cut stays live even if neither path reaches the error yet.
#include "incremental_split_loop_false.c"
