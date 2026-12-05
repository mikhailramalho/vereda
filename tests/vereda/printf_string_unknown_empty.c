// A known first NUL settles the read without a bound on the rest of the object.
// RUN: -m32 --force-malloc-success
// RUN: -m64 --force-malloc-success
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <stdlib.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n >= 1);
  char *p = malloc(n);
  if (!p) return 0;
  p[0] = 0;
  printf("%1s", p);
  free(p);
}
