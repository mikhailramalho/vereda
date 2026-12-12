// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// Keeping the initial slot throughout is feasible even under the deep guard.
#include "guarded_pointer_slot_load.h"

int main(void) {
  if (load_slot() == &target)
    reach_error();
}
