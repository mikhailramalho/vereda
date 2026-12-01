// memset, memcpy and memchr on a null pointer with length 0 touch no byte,
// so nothing fails (C2y 7.26.1p2; ESBMC checks memcmp and memchr so too).
// The length is nondet, and 0 exactly where the pointer is null.
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>

extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char a[4] = {0}, s[4] = {1, 2, 3, 4};
  int c = __VERIFIER_nondet_int();
  char *p = c ? 0 : a;
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 4 || (c && n != 0))
    return 0;
  memset(p, 7, n);
  memcpy(p, s, n);
  memcpy(s, p, n);
  return memchr(p, 7, n) != 0;
}
