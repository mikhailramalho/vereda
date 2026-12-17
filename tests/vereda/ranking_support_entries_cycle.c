// RUN: -m32 -DCASE=1 --property termination --max-k-step 2
// RUN: -m64 -DCASE=1 --property termination --max-k-step 2
// EXPECT: ^FALSE_TERMINATION$
#include "ranking_support_entries_false.c"
