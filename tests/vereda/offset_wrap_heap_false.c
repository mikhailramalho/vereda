// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// As offset_wrap_pointer_false, into a heap object: p is 2^63 bytes before
// it, and p + j another 2^63, which wraps back to its start (C17 6.5.6p8).
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int *a = malloc(4 * sizeof(int));
  if (!a) return 0;
  a[0] = 5;
  int c = __VERIFIER_nondet_int();
  long i = c ? -(1L << 61) : 0, j = c ? -(1L << 61) : 0;
  int *p = a + i;
  __VERIFIER_assert(p[j] == 5);
  free(a);
}
