// A preceding %n store changes the bytes that a later %s reads.
// RUN: -m32
// RUN: -m64
// RUN: --ub-pointer-check=false
// RUN: --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <string.h>
extern void __VERIFIER_assert(int);
int main(void) {
  union { int n; char s[4]; } u;
  memset(u.s, 'a', sizeof(u.s));
  printf("%n%s", &u.n, u.s);
  __VERIFIER_assert(u.n == 0);
}
