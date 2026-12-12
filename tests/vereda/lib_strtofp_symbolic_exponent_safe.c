// A symbolic decimal exponent must retain its exact result.
// RUN: -m32 --unwind 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 8 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern char __VERIFIER_nondet_char(void);
extern void reach_error(void);
int main(void) {
  char s[4] = {'1', 'e', '0', 0};
  char d = __VERIFIER_nondet_char();
  if (d < '0' || d > '3') return 0;
  s[2] = d;
  double v = strtod(s, 0);
  double want = d == '0' ? 1.0 : d == '1' ? 10.0 : d == '2' ? 100.0 : 1000.0;
  if (v != want) reach_error();
  return 0;
}
