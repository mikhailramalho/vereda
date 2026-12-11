// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// memmove between two choices of the same two arrays, the destination one on the
// negated condition: the bytes are read before any is written (#1365).
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[3] = {1, 2, 3}, b[4] = {1, 2, 3, 4};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 1);
  int *q = p == a ? a + 1 : b;
  memmove(q, p, 2 * sizeof(int));
  __VERIFIER_assert((a[1] == 1 && a[2] == 2 && b[1] == 2) || (b[0] == 1 && b[1] == 2 && a[1] == 2));
}
