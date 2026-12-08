// RUN: -m32 --k-induction --max-k-step 3 --ub-uninit-check
// RUN: -m64 --k-induction --max-k-step 3 --ub-uninit-check
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: a loop transition with printf under --ub-uninit-check
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The printf external havoc does not preserve initialization flags.
// The loop in a callee exercises the bodyless printf summary.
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
