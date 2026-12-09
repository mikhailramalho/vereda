// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// A pointer phi rooted in a heap block allocated before the loop (#376).
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char *q = malloc(2);
  if (!q) return 0;
  char *p = q;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(p == q || p == q + 1);
    p = p == q ? q + 1 : q;
  }
  free(q);
}
