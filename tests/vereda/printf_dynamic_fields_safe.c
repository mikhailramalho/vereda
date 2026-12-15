// RUN: -m32 --unwind 6
// RUN: -m64 --unwind 6
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int width = __VERIFIER_nondet_int();
  int precision = __VERIFIER_nondet_int();
  if (width < -3 || width > 3 || precision < -2 || precision > 3)
    return 0;
  int n = 0;
  printf("%*.*d%n", width, precision, 7, &n);
  __VERIFIER_assert(n >= 0 && n <= 3);
  char fmt[] = "abc%n";
  n = 0;
  printf(fmt, &n);
  __VERIFIER_assert(n == 3);
  int positioned = 0;
  printf("%2$*1$u%3$n", 3, 7u, &positioned);
  __VERIFIER_assert(positioned == 0 || positioned == 3);
}
