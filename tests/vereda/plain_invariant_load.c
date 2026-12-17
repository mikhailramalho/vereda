// RUN: --property unreach-call --no-incremental-bmc
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "kinduction_invariant_load.c"
