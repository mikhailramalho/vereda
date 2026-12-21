// A resumed summary must preserve the walked prefix and cover the suffix.
// Induction bases retain step bounds so the inner finite loop keeps its cut
// until the outer summary can be retried, before the failing prefix is solved.
// Keep two safe prefix iterations before the error so bounded lookahead
// still leaves a cut and exercises the resumed summary.
// RUN: --k-induction -m64 --max-k-step 4
// RUN: --k-induction -m32 --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION UNKNOWN
// EXPECT: Summarised 1 array loop
#define PREFIX_CHECK
#include "summary_suffix.h"
