// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// memset of a nondet length through such a choice: with n == 4 one of a[1] and
// b[0] is filled, and the known zeros must not hide it (#1365).
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[2] = {0, 0}, b[3] = {0, 0, 0};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0);
  p = p == a ? a + 1 : b;
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 4) n = 4;
  memset(p, 1, n);
  __VERIFIER_assert(a[1] != 0x01010101 && b[0] != 0x01010101);
}
