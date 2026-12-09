// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: VERIFICATION FAILED
// Constant scalar conversions are covered by the induction havoc.
#include <stdio.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x, s = 0;
  while (__VERIFIER_nondet_int() && sscanf("1", "%d", &x) == 1)
    if (s == 0) s = 1;
  __VERIFIER_assert(s != 2);
}
