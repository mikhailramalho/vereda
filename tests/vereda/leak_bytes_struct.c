// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// expect SUCCESSFUL (valid-memtrack): a struct's byte field holds the pointer
#include <stdlib.h>
#include <string.h>
struct S {
  void *q;
  unsigned char b[sizeof(void *)];
} g;
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  memcpy(g.b, &p, sizeof p);
  p = 0;
  return 0;
}
