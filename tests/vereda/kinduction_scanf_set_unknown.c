// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The scanset writes text. A successful conversion leaves s at one.
#include <stdio.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char text[4] = "";
  int s = 0;
  while (scanf("%3[a-z]", text) == 1)
    if (s == 0) s = 1;
  __VERIFIER_assert(s != 2);
}
