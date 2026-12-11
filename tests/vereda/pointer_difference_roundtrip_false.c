// RUN: --property-file %S/properties/unreach-call.prp
// RUN: --property-file %S/properties/unreach-call.prp --k-induction
// RUN: -D BRANCH_TEST --property-file %S/properties/unreach-call.prp
// RUN: -D BRANCH_TEST --property-file %S/properties/unreach-call.prp --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A cross-object integer difference constrains an independently rebuilt address.
#include <assert.h>
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
void reach_error(void) { assert(0); }
int main(void) {
  char s[4] = {0};
  char t[4] = {0};
  long d = (long)s - (long)t; /* s's address is only ever subtracted */
#ifdef NATIVE_TEST
  long k = d;
#else
  long k = __VERIFIER_nondet_long();
#endif
#ifdef BRANCH_TEST
  if (k != d)
    return 0;
#else
#ifndef NATIVE_TEST
  __VERIFIER_assume(k == d);
#endif
#endif
  char *p = (char *)((long)t + k); /* the address of s, rebuilt from k */
  *p = 1;
  if (s[0] == 1)
    reach_error();
  return t[0];
}
