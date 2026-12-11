// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// A copy of a nondet length to a choice of a + 4 and b: with n >= 1 one of a[4]
// and b[0] is overwritten, and their older known bytes must not hide it (#1365).
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
char a[2048], b[4096], s[2000];
int main(void) {
  a[4] = 3; a[1500] = 7; b[0] = 3; b[3000] = 7; s[0] = 1; s[1] = 2;
  char *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0 || *p == 3);
  p = p == a ? a + 4 : b;
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 1000) n = 1000;
  memcpy(p, s, n);
  __VERIFIER_assert(a[4] == 3 && b[0] == 3);
}
