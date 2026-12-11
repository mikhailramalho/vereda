// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// As choice_copy_array_safe, with b[1] another value than a[5].
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
char a[2048], b[4096], d[1024];
int main(void) {
  a[4] = 3; a[5] = 9; b[0] = 3; b[1] = 8;
  char *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 0 || *p == 3);
  p = p == a ? a + 4 : b;
  memcpy(d, p, sizeof d);
  __VERIFIER_assert(d[0] == 3 && d[1] == 9 && d[2] == 0);
}
