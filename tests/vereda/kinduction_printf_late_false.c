// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step k = 3 inconclusive
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The violation is beyond the base bound and must prevent an inductive proof.
#include <stdio.h>
extern void __VERIFIER_assert(int);
static void count(void) {
  unsigned i = 0;
  while (i < 100) {
    printf("i=%u", i);
    __VERIFIER_assert(i != 50);
    ++i;
  }
}
int main(void) { count(); }
