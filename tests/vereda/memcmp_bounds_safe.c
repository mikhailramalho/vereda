// Lengths within both objects pass for memcmp and bcmp, from any offset;
// memchr is not length-checked, since it stops at the first match (C17
// 7.24.5.1): here it finds 'b' before its length passes the object.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char a[8] = "abcdefg", b[8] = "abcdxyz";
  unsigned n = __VERIFIER_nondet_uint(), off = __VERIFIER_nondet_uint();
  if (off > 8 || n > 8 - off)
    return 0;
  int r = memcmp(a + off, b + off, n);
  int same = memcmp(a, b, n) == 0;
  char *p = memchr(a, 'b', 100);
  return r + same + (p != 0);
}
