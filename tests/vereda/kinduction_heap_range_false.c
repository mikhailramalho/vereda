// RUN: --k-induction -m32 --max-k-step 5 --property unreach-call
// RUN: --k-induction -m64 --max-k-step 5 --property unreach-call
// EXPECT: ^FALSE_REACH$
// An integer store overlaps the pointer and changes the next destination.
#define OVERWRITE
#include "kinduction_heap_range_safe.c"
