// A later bound replays from a checkpoint after the suffix summary.
// RUN: -m64 --max-k-step 16
// RUN: -m32 --max-k-step 16
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: ^VERIFICATION UNKNOWN
#define REPLAY
#define FALSE_OUTPUT
#include "summary_suffix.h"
