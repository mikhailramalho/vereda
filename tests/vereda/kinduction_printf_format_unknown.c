// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The GNU I flag reaches the generic printf path. The counter still
// increases by at most one on every iteration.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
#include <stdio.h>
static unsigned x;
static void count(void) {
  x = 0;
  while (x < 100) {
    printf("%I*u", 1, x);
    x += __VERIFIER_nondet_uint() & 1;
  }
}
int main(void) {
  count();
  __VERIFIER_assert(x == 100);
}
