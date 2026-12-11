// RUN: --unwind 80
// RUN: -m32 --unwind 80
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *e;
  __VERIFIER_assert(strtod("123456789012345e-22", &e) == 0.0000000123456789012345);
  __VERIFIER_assert(*e == 0);
  __VERIFIER_assert(strtof("16777216", &e) == 16777216.f);
  __VERIFIER_assert(*e == 0);
  __VERIFIER_assert(strtold("1234567890123456789e-27", &e) == 0.000000001234567890123456789L);
  __VERIFIER_assert(*e == 0);
  __VERIFIER_assert(strtod("0x1fffffffffffffp-52", &e) == 0x1.fffffffffffffp0);
  __VERIFIER_assert(*e == 0);
  __VERIFIER_assert(strtof("0xffffffp-23", &e) == 0x1.fffffep0f);
  __VERIFIER_assert(*e == 0);
  __VERIFIER_assert(strtold("0xffffffffffffffffp-63", &e) == 0x1.fffffffffffffffep0L);
  __VERIFIER_assert(*e == 0);
  __VERIFIER_assert(strtod("0x1p-1074", &e) == 0x1p-1074);
  __VERIFIER_assert(strtof("0x1p-149", &e) == 0x1p-149f);
  __VERIFIER_assert(strtold("0x1p-16445", &e) == 0x1p-16445L);
}

