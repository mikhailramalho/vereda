// RUN: -m32 --k-induction --max-k-step 3 --ub-uninit-check
// RUN: -m64 --k-induction --max-k-step 3 --ub-uninit-check
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Arbitrary initialization flags at the header prevent a proof of
// the callee loop with uninitialized reads checked.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
#include <stdio.h>
static unsigned x;
static void count(void) {
  x = 0;
  while (x < 100) {
    printf("i=%u", x);
    x += __VERIFIER_nondet_uint() & 1;
  }
}
int main(void) {
  count();
  __VERIFIER_assert(x == 100);
}
