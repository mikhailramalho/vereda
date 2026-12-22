// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// expect SUCCESSFUL (valid-memtrack): a global char array holds every byte of the pointer at main's return
#include <stdlib.h>
#include <string.h>
unsigned char g[sizeof(void *)];
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  memcpy(g, &p, sizeof p);
  p = 0;
  return 0;
}
