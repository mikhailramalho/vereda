// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 10
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
// A declared pointer to the byte below its block.
#include <stdint.h>
#include <stdlib.h>
char *g;

int main(void) {
  g = malloc(8);
  if (g)
    g = (char *)((uintptr_t)g - 1);
  return 0;
}
