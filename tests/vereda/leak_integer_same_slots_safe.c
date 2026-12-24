// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An address read at an unknown index, where every slot holds it.
#include <stdint.h>
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
uintptr_t t[2], g;
int main(void) {
  unsigned i = __VERIFIER_nondet_uint() % 2;
  t[0] = t[1] = (uintptr_t)malloc(4);
  g = t[i];
  t[0] = t[1] = 0;
  return 0;
}
