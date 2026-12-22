// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// expect FAILED (valid-memtrack): the last byte is not copied; it stays 0xff, where the pointer's is 0
#include <stdlib.h>
#include <string.h>
unsigned char g[sizeof(void *)];
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  memset(g, 0xff, sizeof g);
  memcpy(g, &p, sizeof p - 1);
  p = 0;
  return 0;
}
