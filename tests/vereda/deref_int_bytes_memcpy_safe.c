// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// Integer bytes copied into a pointer before any integer-to-pointer
// conversion: the address decodes against the objects present (#1836).
#include <stdint.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
int a[2];
int main(void) {
  uintptr_t x = (uintptr_t)&a[1];
  int *p;
  memcpy(&p, &x, sizeof p);
  int r = *p;
  if (__VERIFIER_nondet_int() == 7)
    return (int *)(uintptr_t)0xC000 == &a[0];
  return r;
}
