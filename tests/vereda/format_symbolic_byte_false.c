// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// An arbitrary format byte keeps the opaque destination summary available.
#include <stdio.h>
extern char __VERIFIER_nondet_char(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int main(void) {
  char f[] = "ab%n";
  f[0] = __VERIFIER_nondet_char();
  __VERIFIER_assume(f[0] >= 'A' && f[0] <= 'Z');
  int n = -1;
  int r = printf(f, &n);
  if (r >= 0 && n != 3)
    reach_error();
}
