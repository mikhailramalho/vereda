// RUN: -m32 --unwind 2 -DCASE=1
// RUN: -m64 --unwind 2 -DCASE=1
// RUN: -m32 --unwind 2 -DCASE=2
// RUN: -m64 --unwind 2 -DCASE=2
// RUN: -m32 --unwind 2 -DCASE=3
// RUN: -m64 --unwind 2 -DCASE=3
// RUN: -m32 --unwind 2 -DCASE=4
// RUN: -m64 --unwind 2 -DCASE=4
// RUN: -m32 --unwind 2 -DCASE=5
// RUN: -m64 --unwind 2 -DCASE=5
// RUN: -m32 --unwind 2 -DCASE=6
// RUN: -m64 --unwind 2 -DCASE=6
// RUN: -m32 --unwind 2 -DCASE=7
// RUN: -m64 --unwind 2 -DCASE=7
// EXPECT: ^VERIFICATION FAILED$
// Counts may exceed ten digits, narrow to negative, or exceed INT_MAX.
#include <assert.h>
#include <limits.h>
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int n = 0;
#if CASE == 1
  printf("%d%n", INT_MIN, &n);
  assert(n <= 10);
#elif CASE == 2
  int width = __VERIFIER_nondet_int();
  __VERIFIER_assume(width == 64);
  printf("%*d%n", width, 7, &n);
  assert(n <= 63);
#elif CASE == 3
  int precision = __VERIFIER_nondet_int();
  __VERIFIER_assume(precision == 128);
  printf("%.*d%n", precision, 7, &n);
  assert(n <= 127);
#elif CASE == 4
  signed char small = 0;
  printf("%128d%hhn", 1, &small);
  assert(small >= 0);
#elif CASE == 5
  short medium = 0;
  printf("%32768d%hn", 1, &medium);
  assert(medium >= 0);
#elif CASE == 6
  printf("X%.*d%n", INT_MAX, 0, &n);
  assert(n >= 0);
#else
  printf("%d%2147483647c%n", 1, 1, &n);
  assert(n >= 0);
#endif
  return 0;
}
