// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The loop in a callee exercises the bodyless printf summary.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
#include <stdio.h>
static void count(void) {
  int n = 0;
  unsigned i = 0;
  while (i < 100) {
    __VERIFIER_assert(n == 0);
    printf("%*.*s%n", 1, 1, "x", &n);
    ++i;
  }
}
int main(void) { count(); }
