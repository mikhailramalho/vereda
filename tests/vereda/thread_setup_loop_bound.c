// RUN: --unwind 1 --property-file %S/properties/valid-memsafety.prp
// RUN: --max-k-step 1 --property-file %S/properties/valid-memsafety.prp
// RUN: --unwindsetname main:0:1 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^FALSE_DEREF$
#include "thread_setup_loop.h"
