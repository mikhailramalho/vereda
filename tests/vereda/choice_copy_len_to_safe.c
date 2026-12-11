// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// memcpy of a nondet length to such a choice, a range write: the known bytes of a
// and b are in the arrays before the range wraps them (#1365).
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[3] = {0, 0, 0}, d = 0x01010101;
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0);
  p = p == a ? a + 1 : b;
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 4) n = 4;
  memcpy(p, &d, n);
  __VERIFIER_assert(n != 4 || a[1] == 0x01010101 || b[0] == 0x01010101);
  __VERIFIER_assert(n != 0 || (a[1] == 0 && b[0] == 0));
  __VERIFIER_assert(a[0] == 0 && b[1] == 0);
}
