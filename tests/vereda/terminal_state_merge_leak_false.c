// RUN: --unwind 5 --property-file %S/properties/valid-memcleanup.prp
// RUN: --unwind 5 --property-file %S/properties/valid-memcleanup.prp -DEXIT_KIND=1
// RUN: --unwind 5 --property-file %S/properties/valid-memcleanup.prp -DEXIT_KIND=2
// EXPECT: ^VERIFICATION FAILED$

// A later allocation failure leaves the earlier allocations unfreed.
#include "terminal_state_merge.c"
