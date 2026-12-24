// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_MEMTRACK$
// The index may be the element that is then cleared.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
uintptr_t g[16];
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  unsigned i = __VERIFIER_nondet_uint() % 16;
  g[i] = (uintptr_t)p;
  p = 0;
  g[3] = 0;
  return 0;
}
