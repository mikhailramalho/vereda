// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// memcpy of a nondet length of at most 4 from such a choice, copied byte by byte
// from the known bytes (#1365).
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[3] = {0, 0, 0}, d = 0;
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0);
  p = p == a ? a + 1 : b;
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 4) n = 4;
  memcpy(&d, p, n);
  __VERIFIER_assert(d == 0);
}
