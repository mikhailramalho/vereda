// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops
// EXPECT: Checking bound k = 2$
// EXPECT: ^FALSE_REACH$
// The loop's own exits are not alternatives pending at its entry.
#define SINGLE
#include "incremental_alternative_exit.c"
