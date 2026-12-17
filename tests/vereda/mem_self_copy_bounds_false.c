// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
// Self-assignment must keep the access checks on the byte.
#include <stdlib.h>
int main(void) {
  unsigned char *p = malloc(1);
  if (!p) return 0;
  p[1] = p[1];
  free(p);
}
