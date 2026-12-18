// RUN: -m32 --k-induction --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// EXPECT: Checking bound k = 1$
// EXPECT-NOT: Checking bound k = [2-9]
#include "thread_setup_loop.h"
