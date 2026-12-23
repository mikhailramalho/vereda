// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// A second loop overwrites every copy of the address.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
uintptr_t g[64];
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  for (int i = 0; i < 64; i++)
    g[i] = (uintptr_t)p;
  p = 0;
  for (int i = 0; i < 64; i++)
    g[i] = i;
  return 0;
}
