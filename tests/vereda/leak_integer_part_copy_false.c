// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// The copy may stop before the address.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
uintptr_t g[8];
int main(void) {
  uintptr_t s[8] = {0};
  unsigned i = __VERIFIER_nondet_uint() % 8, n = __VERIFIER_nondet_uint();
  if (n > sizeof s)
    n = sizeof s;
  s[i] = (uintptr_t)malloc(8);
  memcpy(g, s, n);
  return 0;
}
