// RUN: -m32 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=2
// RUN: -m64 --unwind 2 -DCASE=3
// RUN: -m64 --unwind 2 -DCASE=4
// RUN: -m64 --unwind 2 -DCASE=5
// RUN: -m64 --unwind 2 -DCASE=6
// RUN: -m64 --unwind 2 -DCASE=7
// RUN: -m64 --unwind 2 -DCASE=8
// RUN: -m64 --unwind 2 -DCASE=9
// RUN: -m64 --unwind 2 -DCASE=10
// RUN: -m32 --unwind 2 -DCASE=11
// RUN: -m64 --unwind 2 -DCASE=11
// RUN: -m64 --unwind 2 -DCASE=12
// RUN: -m64 --unwind 2 -DCASE=13
// RUN: -m64 --unwind 2 -DCASE=14
// EXPECT: ^VERIFICATION FAILED$
// Each bound of printf_conversion_counts.c is reached: glibc writes that
// many bytes for the largest pointer, -DBL_MAX and -LDBL_MAX.
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
extern double __VERIFIER_nondet_double(void);
extern long double __VERIFIER_nondet_long_double(void);
extern char __VERIFIER_nondet_char(void);
extern char *__VERIFIER_nondet_pointer(void);

int main(void) {
  int n = 0;
  double d = __VERIFIER_nondet_double();
  char s[4] = {__VERIFIER_nondet_char(), __VERIFIER_nondet_char(), __VERIFIER_nondet_char(), 0};
#if CASE == 1
  printf("%p%n", (void *)-1, &n);
  assert(n < 2 + 2 * (int)sizeof(void *));
#elif CASE == 2
  printf("%p%n", (void *)0, &n);
  assert(n != 5);
#elif CASE == 3
  printf("%s%n", "hello", &n);
  assert(n < 5);
#elif CASE == 4
  printf("%.3s%n", s, &n);
  assert(n < 3);
#elif CASE == 5
  // Unbounded: a string may be longer than INT_MAX, and glibc then stores -1.
  printf("%s%n", __VERIFIER_nondet_pointer(), &n);
  assert(n >= 0);
#elif CASE == 6
  printf("%lc%n", (wint_t)L'a', &n);
  assert(n == 0);
#elif CASE == 7
  printf("%f%n", d, &n);
  assert(n < 317);
#elif CASE == 8
  printf("%e%n", d, &n);
  assert(n < 14);
#elif CASE == 9
  printf("%g%n", d, &n);
  assert(n < 13);
#elif CASE == 10
  printf("%a%n", d, &n);
  assert(n < 24);
#elif CASE == 11
  printf("%Lf%n", __VERIFIER_nondet_long_double(), &n);
  assert(n < 4941);
#elif CASE == 12
  // Narrowing still wraps: 40000 is negative as a short.
  short h = 0;
  printf("%40000s%hn", "x", &h);
  assert(h >= 0);
#elif CASE == 13
  // A symbolic precision leaves the count open, and so past INT_MAX.
  printf("%.*f%n", (int)__VERIFIER_nondet_char(), d, &n);
  assert(n >= 0);
#else
  // Positional arguments are not parsed: no bound, and %2$n is still a write.
  printf("%1$d%2$n", 7, &n);
  assert(n == 0);
#endif
  return 0;
}
