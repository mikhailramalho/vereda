// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A copy of a nondet length up to 2000 from a choice of a + 4 and b: the source
// is read from the arrays at a symbolic offset, after its known bytes went there
// (#1365).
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
  __VERIFIER_assert(n < 2 || (d[0] == 3 && d[1] == 9));
  __VERIFIER_assert(d[2] == 0);
}
