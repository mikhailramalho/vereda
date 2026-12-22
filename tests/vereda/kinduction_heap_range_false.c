// RUN: --k-induction -m32 --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: --k-induction -m64 --max-k-step 5 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^FAILED CHECK: assertion$
// An integer store overlaps the pointer and changes the next destination.
#define OVERWRITE
#include "kinduction_heap_range_safe.c"
