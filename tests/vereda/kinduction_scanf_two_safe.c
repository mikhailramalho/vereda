// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: VERIFICATION FAILED
// Constant scalar conversions are covered by the induction havoc.
#include <stdio.h>
extern void __VERIFIER_assert(int);
int main(void) {
  int x, y, s = 0;
  while (scanf("%d%d", &x, &y) == 2)
    if (s == 0) s = 1;
  __VERIFIER_assert(s != 2);
}
