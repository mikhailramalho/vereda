// RUN: -m32 -DCASE=0 --property termination --max-k-step 2
// RUN: -m64 -DCASE=0 --property termination --max-k-step 2
// RUN: -m32 -DCASE=1 --property termination --max-k-step 2
// RUN: -m64 -DCASE=1 --property termination --max-k-step 2
// RUN: -m32 -DCASE=2 --property termination --max-k-step 2
// RUN: -m64 -DCASE=2 --property termination --max-k-step 2
// EXPECT: ^FALSE_TERMINATION$
#include "ranking_entry_guards_false.c"
