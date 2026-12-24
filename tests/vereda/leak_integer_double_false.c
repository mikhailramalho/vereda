// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// The double that held the only copy of an address is overwritten.
#include <stdlib.h>
union {
  double d;
  void *p;
} a, b;
int main(void) {
  a.p = malloc(8);
  volatile double d = a.d;
  b.d = d;
  a.p = 0;
  b.d = d = 1.0;
  return 0;
}
