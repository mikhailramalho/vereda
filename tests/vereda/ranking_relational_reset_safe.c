// RUN: -m32 -DCASE=1 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DCASE=1 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "ranking_relational_reentry_safe.c"
