// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
char __VERIFIER_nondet_char(void);
int main(void) {
  char s[4];
  s[0] = __VERIFIER_nondet_char();
  s[1] = __VERIFIER_nondet_char();
  s[2] = 0;
  s[3] = 0;
  int n = -7;
  int r = printf("%s%n", s, &n);
  if (r >= 0)
    assert(n >= 0 && n <= 2 && n == r);
  return 0;
}
