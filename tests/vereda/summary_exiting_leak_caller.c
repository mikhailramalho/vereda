// RUN: -m32 --k-induction --max-k-step 2 --memory-leak-check --no-reachable-memory-leak
// RUN: -m64 --k-induction --max-k-step 2 --memory-leak-check --no-reachable-memory-leak
// EXPECT: Summarised
// EXPECT: Proved by base case \(complete unwinding\) at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "kinduction_leak_caller_safe.c"
