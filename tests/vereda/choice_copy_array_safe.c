// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A copy of 1024 bytes, one lambda, from a choice of a + 4 and b: the known bytes
// of both are in the arrays the lambda reads at a symbolic offset (#1365).
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
char a[2048], b[4096], d[1024];
int main(void) {
  a[4] = 3; a[5] = 9; b[0] = 3; b[1] = 9;
  char *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0 || *p == 3);
  p = p == a ? a + 4 : b;
  memcpy(d, p, sizeof d);
  __VERIFIER_assert(d[0] == 3 && d[1] == 9 && d[2] == 0);
}
