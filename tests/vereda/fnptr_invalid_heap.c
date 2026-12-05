// A heap object remains data, including after free.
// RUN: -m32 --force-malloc-success
// RUN: -m64 --force-malloc-success
// RUN: --force-malloc-success --property-file %S/properties/valid-memsafety.prp
// EXPECT: Data object accessed with code type
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
int main(void) {
  void *p = malloc(1);
  free(p);
  ((void (*)(void))p)();
}
