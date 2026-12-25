// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --unwind 10
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The last byte of a declared pointer flipped and flipped back.
#include <stdlib.h>
char *g;

int main(void) {
  g = malloc(8);
  if (g) {
    ((unsigned char *)&g)[sizeof g - 1] ^= 0xff;
    ((unsigned char *)&g)[sizeof g - 1] ^= 0xff;
  }
  return 0;
}
