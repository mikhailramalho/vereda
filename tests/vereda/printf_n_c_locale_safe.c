// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// setlocale with "C" or "POSIX" keeps the C locale's one-byte decimal
// point and its lack of grouping (#1390).
#include <assert.h>
#include <locale.h>
#include <stdio.h>
extern double __VERIFIER_nondet_double(void);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int n = 0, x = __VERIFIER_nondet_int();
  double d = __VERIFIER_nondet_double();
  setlocale(LC_ALL, "C");
  printf("%f%n", d, &n);
  assert(n >= 0 && n <= 317);
  setlocale(LC_NUMERIC, "");
  setlocale(LC_NUMERIC, "POSIX");
  n = 0;
  printf("%'d%n", x, &n);
  assert(n >= 0 && n <= 11);
  return 0;
}
