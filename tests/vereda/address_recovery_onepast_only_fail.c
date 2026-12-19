// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: array bounds violated
#include <stdint.h>
extern unsigned int __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
char a[4];
int main(void) {
  uintptr_t t = (uintptr_t)a + 4;
  uintptr_t hi = __VERIFIER_nondet_uint(), lo = __VERIFIER_nondet_uint();
  __VERIFIER_assume(hi == (t >> 16));
  __VERIFIER_assume(lo == (t & 0xffffu));
  *(char *)((hi << 16) | lo) = 1;   /* one past a, where no object starts */
  return 0;
}
