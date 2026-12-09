// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The loop in a callee exercises the bodyless printf summary.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
#include <stdio.h>
static void count(void) {
  unsigned i = 0;
  while (i < 100) {
    printf("i=%u", i);
    __VERIFIER_assert(i != 1);
    ++i;
  }
}
int main(void) { count(); }
