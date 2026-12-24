// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The integer refers to whichever block is now at its address.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
uintptr_t g;
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  g = (uintptr_t)p;
  free(p);
  p = malloc(8);
  if ((uintptr_t)p != g)
    free(p);
  return 0;
}
