// RUN: --unwind 5 --property-file %S/properties/valid-memcleanup.prp --force-malloc-success=false
// RUN: --unwind 5 --property-file %S/properties/valid-memcleanup.prp -DEXIT_KIND=1 --force-malloc-success=false
// RUN: --unwind 5 --property-file %S/properties/valid-memcleanup.prp -DEXIT_KIND=2 --force-malloc-success=false
// EXPECT: ^VERIFICATION FAILED$

// A later allocation failure leaves the earlier allocations unfreed.
#include "terminal_state_merge.c"
