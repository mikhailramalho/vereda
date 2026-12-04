// Wide conversion can fail without requiring a native scan of a symbolic allocation.
// RUN: --ub-pointer-check=false
// RUN: --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n >= sizeof(wchar_t));
  wchar_t *p = malloc(n);
  if (p) {
    int count = 7;
    printf("%ls%n", p, &count);
    free(p);
  }
}
