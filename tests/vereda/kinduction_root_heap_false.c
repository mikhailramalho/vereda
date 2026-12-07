// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// The heap root's pre-state takes any offset; the violation needs 200
// iterations.
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char *q = malloc(300);
  if (!q) return 0;
  char *p = q;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(p != q + 200);
    p = p == q + 250 ? q : p + 1;
  }
  free(q);
}
