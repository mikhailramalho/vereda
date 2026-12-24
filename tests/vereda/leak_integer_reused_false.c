// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// The integer names a freed block; the new one need not be there.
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
  p = 0;
  return 0;
}
