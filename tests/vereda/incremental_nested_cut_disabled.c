// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 3 --no-summarize-array-loops --folded-term-budget 0
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 3 --no-summarize-array-loops --folded-term-budget 0
// EXPECT-NOT: Replaying inputs at a nested loop cut
// EXPECT: Checking bound k = 3$
// EXPECT: ^VERIFICATION UNKNOWN
// With extensions disabled the unfinished loops remain live.
#include "incremental_nested_cut_false.c"
