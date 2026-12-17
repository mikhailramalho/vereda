// RUN: --property unreach-call --unwind 1
// RUN: --property unreach-call --unwindsetname main:0:1
// EXPECT-NOT: Invariant global loads exclude
// EXPECT: unwinding assertion loop 0
// EXPECT: ^VERIFICATION FAILED$
#include "kinduction_invariant_load.c"
