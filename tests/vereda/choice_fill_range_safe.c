// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// memset of a nondet length up to 1200 through a choice of a + 4 and b: the bytes
// outside the range keep their known values, those inside are 5 (#1365).
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
char a[2048], b[4096];
int main(void) {
  a[4] = 3; a[1500] = 7; b[0] = 3; b[3000] = 7;
  char *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0 || *p == 3);
  p = p == a ? a + 4 : b;
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 1200) n = 1200;
  memset(p, 5, n);
  __VERIFIER_assert(n == 0 || a[4] == 5 || b[0] == 5);
  __VERIFIER_assert(n != 0 || (a[4] == 3 && b[0] == 3));
  __VERIFIER_assert(a[1500] == 7 && b[3000] == 7 && a[0] == 0);
}
