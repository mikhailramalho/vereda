// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An integer computed from a pointer refers to the block it points into.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
uintptr_t g;
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  g = (uintptr_t)p + 4;
  p = 0;
  return 0;
}
