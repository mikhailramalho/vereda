// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// In the C locale the decimal point is one byte and the grouping flag adds
// nothing, and a string ends at the latest at a byte known to be zero
// (#1390). A count is 0 where an output error stopped before %n.
#include <assert.h>
#include <locale.h>
#include <stdio.h>
extern double __VERIFIER_nondet_double(void);
extern int __VERIFIER_nondet_int(void);
extern char __VERIFIER_nondet_char(void);

int main(void) {
  int n = 0, x = __VERIFIER_nondet_int();
  double d = __VERIFIER_nondet_double();
  char s[5] = {__VERIFIER_nondet_char(), __VERIFIER_nondet_char(), __VERIFIER_nondet_char(), 0,
               __VERIFIER_nondet_char()};
  printf("%s%n", s, &n);
  assert(n >= 0 && n <= 3);
  n = 0;
  printf("%s|%2s%n", s + 1, s + 3, &n);
  assert(n == 0 || (n >= 3 && n <= 5));
  n = 0;
  printf("%f%n", d, &n);
  assert(n >= 0 && n <= 317);
  n = 0;
  printf("%e|%g|%a%n", d, d, d, &n);
  assert(n >= 0 && n <= 14 + 1 + 13 + 1 + 24);
  n = 0;
  printf("%'d%n", x, &n);
  assert(n >= 0 && n <= 11);
  n = 0;
  printf("%'.2f%n", d, &n);
  assert(n >= 0 && n <= 313);
  // Another category leaves the numeric locale alone.
  setlocale(LC_CTYPE, "");
  n = 0;
  printf("%f%n", d, &n);
  assert(n >= 0 && n <= 317);
  setlocale(LC_NUMERIC, "");
  n = 0;
  printf("%f%n", d, &n);
  assert(n >= 0 && n <= 317 + 15);
  return 0;
}
