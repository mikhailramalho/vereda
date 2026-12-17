// RUN: --property unreach-call --max-k-step 1
// RUN: --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "kinduction_invariant_load.c"
