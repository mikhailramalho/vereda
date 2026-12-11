// RUN: -m64 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=2
// RUN: -m64 --unwind 2 -DCASE=3
// RUN: -m64 --unwind 2 -DCASE=4
// RUN: -m64 --unwind 2 -DCASE=5
// RUN: -m64 --unwind 2 -DCASE=6
// RUN: -m64 --unwind 2 -DCASE=7
// RUN: -m64 --unwind 2 -DCASE=8
// EXPECT: ^VERIFICATION FAILED$
// The bounds of printf_locale_counts.c are reached, and do not hold once
// the numeric locale may have changed or the string has no known end.
#include <assert.h>
#include <locale.h>
#include <stdio.h>
extern double __VERIFIER_nondet_double(void);
extern int __VERIFIER_nondet_int(void);
extern char __VERIFIER_nondet_char(void);

int main(void) {
  int n = 0, x = __VERIFIER_nondet_int();
  double d = __VERIFIER_nondet_double();
  char s[4] = {__VERIFIER_nondet_char(), __VERIFIER_nondet_char(), __VERIFIER_nondet_char(), 0};
#if CASE == 1
  printf("%s%n", s, &n);
  assert(n < 3);
#elif CASE == 2
  // The end is known only symbolically, which gives no bound yet.
  s[3] = __VERIFIER_nondet_char();
  if (s[3])
    return 0;
  printf("%s%n", s, &n);
  assert(n >= 0);
#elif CASE == 3
  printf("%f%n", d, &n);
  assert(n < 317);
#elif CASE == 4
  printf("%'d%n", x, &n);
  assert(n < 11);
#elif CASE == 5
  // A locale may have a longer decimal point.
  setlocale(LC_NUMERIC, "");
  printf("%f%n", d, &n);
  assert(n <= 317);
#elif CASE == 6
  // A locale may group digits with a separator of any length.
  setlocale(LC_ALL, "");
  printf("%'d%n", x, &n);
  assert(n >= 0);
#elif CASE == 7
  if (x)
    setlocale(LC_NUMERIC, "");
  printf("%'d%n", x, &n);
  assert(n >= 0);
#else
  printf("%g%n", d, &n);
  assert(n < 13);
#endif
  return 0;
}
