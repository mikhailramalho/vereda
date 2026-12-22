// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// expect FAILED (valid-memtrack): the pointer's bytes, rotated by one, form
// another address
#include <stdlib.h>
#include <string.h>
unsigned char g[sizeof(void *)];
int main(void) {
  unsigned char h[sizeof(void *)];
  void *p = malloc(8);
  if (!p)
    return 0;
  memcpy(h, &p, sizeof p);
  p = 0;
  memcpy(g, h + 1, sizeof h - 1);
  memcpy(g + sizeof h - 1, h, 1);
  return 0;
}
