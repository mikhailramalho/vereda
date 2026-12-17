// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A successful allocation selects one destination. A choice between two
// successful allocations must still preserve the bytes of the other one.
#include <stdlib.h>
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (!n || n > 8192)
    return 0;
  unsigned char *a = malloc(n), *b = malloc(n), *src = malloc(n);
  if (!a || !b || !src)
    return 0;
  memset(src, 7, n);
  a[n - 1] = 1;
  b[n - 1] = 2;
  unsigned pick = __VERIFIER_nondet_uint();
  memmove(pick ? a : b, src, n);
  __VERIFIER_assert(a[n - 1] == (pick ? 7 : 1));
  __VERIFIER_assert(b[n - 1] == (pick ? 2 : 7));
  free(a);
  free(b);
  free(src);
}
