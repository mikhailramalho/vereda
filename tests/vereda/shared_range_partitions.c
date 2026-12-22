// RUN: -m32 --unwind 1
// RUN: -m64 --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The copy is common to all candidate partitions. A later store must
// still win, and outside the copy each object keeps its own bytes.
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned char *a = calloc(4096, 1), *b = calloc(4096, 1), *c = calloc(4096, 1);
  unsigned char *src = calloc(4096, 1);
  if (!a || !b || !c || !src)
    return 0;
  unsigned d = __VERIFIER_nondet_uint(), r = __VERIFIER_nondet_uint();
  unsigned n = __VERIFIER_nondet_uint(), k = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 4096 && k < 4096);
  unsigned char *dst = d == 0 ? a : d == 1 ? b : c;
  unsigned char *p = r == 0 ? a : r == 1 ? b : c;
  a[k] = 1;
  b[k] = 2;
  c[k] = 3;
  src[k] = 4;
  memcpy(dst, src, n);
  if (r & 4)
    dst[8] = 5;
  unsigned expected = p == a ? 1 : p == b ? 2 : 3;
  if (p == dst && k < n)
    expected = 4;
  if (p == dst && (r & 4) && k == 8)
    expected = 5;
  __VERIFIER_assert(p[k] == expected);
}
