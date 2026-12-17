// RUN: -m32 -DCASE=1 --property termination --max-k-step 4
// RUN: -m64 -DCASE=1 --property termination --max-k-step 4
// EXPECT: ^TRUE$
#include "ranking_relational_reentry_safe.c"
