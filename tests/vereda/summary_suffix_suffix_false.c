// A resumed summary must preserve the walked prefix and cover the suffix.
// RUN: -m64 --max-k-step 4
// RUN: -m32 --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION UNKNOWN
// EXPECT: Summarised 1 array loop
#define SUFFIX_CHECK
#include "summary_suffix.h"
