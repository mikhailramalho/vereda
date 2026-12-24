// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 32 --no-summarize-array-loops
// EXPECT: Checking bound k = 2$
// EXPECT: ^FALSE_REACH$
// A second path through a loop-free helper needs no deeper bound.
#define ACYCLIC
#include "incremental_alternative_exit.c"
