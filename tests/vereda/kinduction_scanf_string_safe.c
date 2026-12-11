// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: VERIFICATION FAILED
// A separate scalar store already havocs the complete string object.
#include <stdio.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char text[4] = "";
  while (__VERIFIER_nondet_int()) {
    text[3] = 0;
    if (scanf("%3s", text) == 1)
      __VERIFIER_assert(text[3] == 0);
  }
}
