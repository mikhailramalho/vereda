// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <stdio.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int c = 0;
  const char *fmt = __VERIFIER_nondet_int() ? "x%n" : "y%n";
  while (__VERIFIER_nondet_int()) {
    __VERIFIER_assert(c == 0);
    printf(fmt, &c);
  }
  return 0;
}
