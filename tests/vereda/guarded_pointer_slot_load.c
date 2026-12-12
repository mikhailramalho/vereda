// RUN: -m64 --incremental-bmc --property-file %S/properties/unreach-call.prp
// RUN: -m32 --incremental-bmc --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "guarded_pointer_slot_load.h"

int main(void) {
  int *value = load_slot();
  if (value && value != &target)
    reach_error();
}
