// RUN: -m32 -DCASE=1 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=1 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
#include "ranking_support_entries_false.c"
