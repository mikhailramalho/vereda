// RUN: -m32 --ub-pointer-check
// RUN: -m64 --ub-pointer-check
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A crossing low heap allocation placed after two ordinary globals remains
// disjoint from both (it may meet them at one past), including when the second global takes arbitrary ordinary order (#2216, #2228).
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

extern void __VERIFIER_assume(int);

int g1, g2;

int main(void) {
  uintptr_t u1 = (uintptr_t)&g1;
  uintptr_t u2 = (uintptr_t)&g2;
  int *p = malloc(8192);
  __VERIFIER_assume(p != 0);
  uintptr_t up = (uintptr_t)p;
  assert(u1 >= 4096 && u2 >= 4096);
  assert(u1 + sizeof(int) <= u2 || u2 + sizeof(int) <= u1);
  if (up < 4096) {
    assert(up + 8192 <= u1 && up + 8192 <= u2);
  } else {
    assert(up + 8192 <= u1 || u1 + sizeof(int) <= up);
    assert(up + 8192 <= u2 || u2 + sizeof(int) <= up);
  }
  free(p);
  return 0;
}
