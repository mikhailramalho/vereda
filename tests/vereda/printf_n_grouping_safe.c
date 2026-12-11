// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Outside the C locale the grouping flag puts a separator, one character
// of at most MB_LEN_MAX bytes, between digits of the integer part, so the
// counts stay below INT_MAX (#1390).
#include <assert.h>
#include <locale.h>
#include <stdio.h>
extern double __VERIFIER_nondet_double(void);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int n = 0, x = __VERIFIER_nondet_int();
  double d = __VERIFIER_nondet_double();
  setlocale(LC_NUMERIC, "");
  printf("%'d%n", x, &n);
  assert(n >= 0 && n <= 11 + 9 * 16);
  n = 0;
  printf("%'lu|%'.3f|%'g%n", (unsigned long)x, d, d, &n);
  assert(n >= 0);
  return 0;
}
