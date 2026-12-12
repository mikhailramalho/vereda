// A symbolic significand with a fixed fractional scale converts exactly.
// RUN: -m64 --unwind 16 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --unwind 16 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int main(void) {
  int digit = __VERIFIER_nondet_int();
  __VERIFIER_assume(digit >= 1 && digit <= 9);
  char s[] = {(char)(digit + '0'), '.', '5', 0};
  int n = digit * 10 + 5;
  if (strtof(s, 0) != (float)n / 10.0f ||
      strtod(s, 0) != (double)n / 10.0 ||
      strtold(s, 0) != (long double)n / 10.0L)
    reach_error();
  return 0;
}
