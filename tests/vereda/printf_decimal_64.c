// RUN: -m64 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A 64-bit decimal conversion is written as three pieces below 10^9, each
// divided as 32 bits (#1326): the length is that of the whole value, and
// the last character is a digit.
#include <stdio.h>
extern unsigned long long __VERIFIER_nondet_ulonglong(void);
extern void reach_error(void);

int main(void) {
  char b[32];
  unsigned long long x = __VERIFIER_nondet_ulonglong();
  int n = snprintf(b, sizeof b, "%llu", x);
  if (n < 1 || n > 20 || b[n] || b[n - 1] < '0' || b[n - 1] > '9' || (n > 9) != (x >= 1000000000) ||
      (n > 18) != (x >= 1000000000000000000ull) || (n > 19) != (x >= 10000000000000000000ull))
    reach_error();
  return 0;
}
