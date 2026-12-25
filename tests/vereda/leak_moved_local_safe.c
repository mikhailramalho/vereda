// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 10
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A local pointer moved within its block when the program exits.
#include <stdlib.h>

int main(void) {
  char *p = malloc(8);
  if (p)
    p += 7;
  exit(p == (char *)1);
}
