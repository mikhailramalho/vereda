// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 10
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// One local walks to the end of the block; the other still points to it.
#include <stdlib.h>

int main(void) {
  char *a = malloc(8);
  if (!a)
    return 0;
  char *p = a;
  while (p < a + 8)
    *p++ = 1;
  exit(a[7] - 1);
}
