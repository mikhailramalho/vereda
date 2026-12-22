// RUN: -m32 -DCASE=0 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=0 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 -DCASE=1 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=1 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 -DCASE=2 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=2 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
#include "ranking_entry_guards_false.c"
