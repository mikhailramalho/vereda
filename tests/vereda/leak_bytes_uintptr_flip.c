// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// expect FAILED (valid-memtrack): the changed integer no longer holds the pointer
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
uintptr_t g;
int main(void) {
  void *p = malloc(8);
  if (!p)
    return 0;
  g = (uintptr_t)p;
  p = 0;
  if (__VERIFIER_nondet_int())
    g ^= 0xff; // outside the block; g ^ 1 would still point into it
  return 0;
}
