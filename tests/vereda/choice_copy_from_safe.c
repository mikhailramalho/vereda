// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// memcpy of a fixed length from a choice of a + 1 and b whose object and offset
// choose on opposite conditions: every byte read is a known byte (#1365).
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[3] = {0, 0, 0}, d = 7;
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0);
  p = p == a ? a + 1 : b;
  memcpy(&d, p, sizeof d);
  __VERIFIER_assert(d == 0);
}
