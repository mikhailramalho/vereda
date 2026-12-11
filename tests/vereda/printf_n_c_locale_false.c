// RUN: -m64 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=2
// EXPECT: ^VERIFICATION FAILED$
// The bound of printf_n_c_locale_safe.c is reached (-DBL_MAX), and does
// not hold after a locale other than "C" or "POSIX".
#include <assert.h>
#include <locale.h>
#include <stdio.h>
extern double __VERIFIER_nondet_double(void);

int main(void) {
  int n = 0;
  double d = __VERIFIER_nondet_double();
#if CASE == 1
  setlocale(LC_ALL, "POSIX");
  printf("%f%n", d, &n);
  assert(n < 317);
#else
  setlocale(LC_ALL, "C");
  setlocale(LC_NUMERIC, "C.UTF-8");
  printf("%f%n", d, &n);
  assert(n <= 317);
#endif
  return 0;
}
