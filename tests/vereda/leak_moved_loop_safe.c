// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 10
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A declared pointer a loop moves to the last byte of its block.
#include <stdlib.h>
char *g;

int main(void) {
  g = malloc(8);
  if (!g)
    return 0;
  for (int i = 0; i < 7; i++)
    g++;
  return 0;
}
