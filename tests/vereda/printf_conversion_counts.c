// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Pointer, string, wide character and floating output has a bounded count
// (#1132, #1273). A count is 0 where an output error stopped before %n.
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
extern double __VERIFIER_nondet_double(void);
extern char __VERIFIER_nondet_char(void);

int main(void) {
  int n = 0, digits = 2 * (int)sizeof(void *);
  double d = __VERIFIER_nondet_double();
  long double e = d;
  char s[4] = {__VERIFIER_nondet_char(), __VERIFIER_nondet_char(), __VERIFIER_nondet_char(), 0};
  printf("%p%n", (void *)s, &n);
  assert(n == 0 || (n >= 3 && n <= 2 + digits));
  n = 0;
  printf("%+p%n", (void *)s, &n);
  assert(n >= 0 && n <= 3 + digits);
  n = 0;
  printf("%20p%n", (void *)0, &n);
  assert(n == 0 || n == 20);
  n = 0;
  printf("%s%n", "hello", &n);
  assert(n == 0 || n == 5);
  n = 0;
  printf("%.3s|%8.*s%n", "hello", 2, "hello", &n);
  assert(n == 0 || n == 12);
  n = 0;
  printf("%.2s%n", s, &n);
  assert(n >= 0 && n <= 2);
  n = 0;
  printf("%6.*s%n", 9, s, &n);
  assert(n == 0 || (n >= 6 && n <= 9));
  n = 0;
  printf("%lc%n", (wint_t)L'a', &n);
  assert(n >= 0 && n <= 16);
  // The decimal point may take 16 bytes (MB_LEN_MAX) in some locale.
  n = 0;
  printf("%f%n", d, &n);
  assert(n >= 0 && n <= 317 + 15);
  n = 0;
  printf("%.0f%n", d, &n);
  assert(n >= 0 && n <= 310);
  n = 0;
  printf("%e%n", d, &n);
  assert(n >= 0 && n <= 14 + 15);
  n = 0;
  printf("%G%n", d, &n);
  assert(n >= 0 && n <= 13 + 15);
  n = 0;
  printf("%a%n", d, &n);
  assert(n >= 0 && n <= 24 + 15);
  n = 0;
  printf("%400.2f%n", d, &n);
  assert(n == 0 || n == 400);
  n = 0;
  printf("%Lf%n", e, &n);
  assert(n >= 0 && n <= 4941 + 15);
  n = 0;
  printf("%Le%n", e, &n);
  assert(n >= 0 && n <= 15 + 15);
  n = 0;
  printf("%La%n", e, &n);
  assert(n >= 0 && n <= 27 + 15);
  return 0;
}
