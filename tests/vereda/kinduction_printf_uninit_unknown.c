// RUN: -m32 --k-induction --max-k-step 3 --ub-uninit-check
// RUN: -m64 --k-induction --max-k-step 3 --ub-uninit-check
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Formatted output preserves the private counter and its initialization,
// so the callee loop proves with uninitialized reads checked.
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
