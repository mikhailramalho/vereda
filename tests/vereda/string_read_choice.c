// RUN: --unwind 2 -DCASE=1
// RUN: --unwind 2 -DCASE=2
// RUN: --unwind 2 -DCASE=3
// RUN: --unwind 2 -DCASE=4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A string through a choice of objects, each holding a zero byte, or read
// no further than a precision, stays in its object (#1504).
#include <stdio.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char *bad = __builtin_alloca(10), *good = __builtin_alloca(11);
  char *d = __VERIFIER_nondet_int() ? bad : good;
#if CASE == 1
  memcpy(d, "AAAAAAAAA", 10);
  puts(d);
#elif CASE == 2
  memcpy(d, "AAAAAAAAA", 10);
  printf("%s\n", d);
#elif CASE == 3
  memcpy(d, "AAAAAAAAAA", 10);
  printf("%.10s\n", d);
#else
  char a[4] = "abc", b[7] = "abcdef";
  char *e = __VERIFIER_nondet_int() ? a : b;
  puts(e);
  printf("%s\n", e);
#endif
  return 0;
}
