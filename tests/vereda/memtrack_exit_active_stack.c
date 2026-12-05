// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
// RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success -m32
// EXPECT: ^TRUE$
// An active stack slot holds its allocation even without pointer checks.
#include <stdlib.h>
int main(void) {
  int *volatile p = malloc(4);
  exit(0);
}
