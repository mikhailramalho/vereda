// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// As choice_copy_range_from_safe: with n >= 2, d[1] is 9.
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
char a[2048], b[4096], d[2000];
int main(void) {
  a[4] = 3; a[5] = 9; b[0] = 3; b[1] = 9;
  char *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0 || *p == 3);
  p = p == a ? a + 4 : b;
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 2000) n = 2000;
  memcpy(d, p, n);
  __VERIFIER_assert(d[1] == 0);
}
