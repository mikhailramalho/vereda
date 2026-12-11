// RUN: -m64 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=2
// EXPECT: ^VERIFICATION FAILED$
// The bounds of printf_n_grouping_safe.c leave room for separators:
// en_US.UTF-8 prints INT_MIN as -2,147,483,648 and -1e9 with %'.0f as
// -1,000,000,000.
#include <assert.h>
#include <locale.h>
#include <stdio.h>
extern double __VERIFIER_nondet_double(void);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int n = 0, x = __VERIFIER_nondet_int();
  double d = __VERIFIER_nondet_double();
  setlocale(LC_NUMERIC, "en_US.UTF-8");
#if CASE == 1
  printf("%'d%n", x, &n);
  assert(n <= 13);
#else
  printf("%'.0f%n", d, &n);
  assert(n <= 13);
#endif
  return 0;
}
