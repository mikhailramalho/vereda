// RUN: --property-file %S/properties/unreach-call.prp
// RUN: --property-file %S/properties/unreach-call.prp --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A cross-object integer difference constrains an independently rebuilt address.
#include <assert.h>
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
void reach_error(void) { assert(0); }
__attribute__((noinline)) static long dist(char *a, char *b) { return (long)a - (long)b; }
int main(void) {
  char s[4] = {0};
  char t[4] = {0};
  long d = dist(s, t);
#ifdef NATIVE_TEST
  long k = d;
#else
  long k = __VERIFIER_nondet_long();
  __VERIFIER_assume(k == d);
#endif
  char *p = (char *)((long)t + k); /* the address of s, rebuilt from k */
  *p = 1;
  if (s[0] == 1)
    reach_error();
  return t[0];
}
