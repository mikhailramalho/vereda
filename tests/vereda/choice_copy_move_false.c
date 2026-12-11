// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// As choice_copy_move_safe: a[2] is overwritten when the pointers are into a.
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[3] = {1, 2, 3}, b[4] = {1, 2, 3, 4};
  int *p = __VERIFIER_nondet_uint() ? a : b;
  __VERIFIER_assert(*p == 1);
  int *q = p == a ? a + 1 : b;
  memmove(q, p, 2 * sizeof(int));
  __VERIFIER_assert(a[2] == 3);
}
