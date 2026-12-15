// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[2] = {1, 2};
  uintptr_t u = (uintptr_t)a;
  u += __VERIFIER_nondet_int() ? sizeof(int) : 0;
  int *p = (int *)u;
  p += 2;
  return *p;
}
