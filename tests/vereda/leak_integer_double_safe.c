// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An address copied through a double.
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
  return 0;
}
