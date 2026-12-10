// RUN: -m64 --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An integer conversion of a nondet value writes its digits in steps that
// do not depend on the value, so the bound stays at what the format's own
// characters need; a loop ending on the value took it past the 10 digits
// of an int.
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  char b[32];
  int v = __VERIFIER_nondet_int();
  int n = snprintf(b, sizeof b, "%d", v);
  if (n < 1 || n > 11 || b[n] || (b[0] == '-') != (v < 0))
    reach_error();
  unsigned x = __VERIFIER_nondet_uint();
  n = snprintf(b, sizeof b, "%x", x);
  if (n < 1 || n > 8 || b[n] || (n == 8) != (x >= 0x10000000u) || (b[0] == '0') != (x == 0))
    reach_error();
  n = snprintf(b, sizeof b, "%o", x);
  if (n != (x >= 1u << 30 ? 11 : x >= 1u << 27 ? 10 : n) || b[n] || b[n - 1] != '0' + (x & 7))
    reach_error();
  return 0;
}
