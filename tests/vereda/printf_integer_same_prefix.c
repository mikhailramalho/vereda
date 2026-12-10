// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Consecutive %n conversions observe the same count before narrowing.
#include <assert.h>
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a = 0, b = 0;
  short c = 0;
  printf("%8d%n%n%hn", __VERIFIER_nondet_int(), &a, &b, &c);
  assert(a == b && b == c);
  return 0;
}
