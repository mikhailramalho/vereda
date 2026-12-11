// RUN: --unwind 2 -DCASE=1
// RUN: --unwind 2 -DCASE=2
// RUN: --unwind 2 -DCASE=3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.array-bounds-violated\.1\]
// A string through a choice of two objects, with no zero byte in the one
// that has no room for it, is read past that object (#1504).
#include <stdio.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char *bad = __builtin_alloca(10), *good = __builtin_alloca(11);
  char *d = __VERIFIER_nondet_int() ? bad : good;
  memcpy(d, "AAAAAAAAAA", 10);
#if CASE == 1
  puts(d);
#elif CASE == 2
  printf("%s\n", d);
#else
  printf("%.10s|%.11s\n", d, d);
#endif
  return 0;
}
