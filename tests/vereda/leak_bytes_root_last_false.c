// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// Changing the last byte of a pointer variable loses the block too.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
void *g;
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  g = p;
  p = 0;
  ((unsigned char *)&g)[sizeof g - 1] ^= 0xff;
  return 0;
}
