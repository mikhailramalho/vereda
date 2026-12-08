// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
// The loop in a callee exercises the bodyless printf summary.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
#include <stdio.h>
static void count(void) {
  int n = 0;
  unsigned i = 0;
  while (i < 100) {
    printf("x%n", &n);
    __VERIFIER_assert(n == 1);
    i += __VERIFIER_nondet_uint() & 1;
  }
}
int main(void) { count(); }
