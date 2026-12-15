// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^FALSE_DEREF$
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = 0;
  uintptr_t u = __VERIFIER_nondet_uint();
  int *p = __VERIFIER_nondet_int() ? (int *)u : &x;
  return p != &x ? *p : 0;
}
