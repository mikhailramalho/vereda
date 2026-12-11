// RUN: --unwind 2 -DCASE=1
// RUN: --unwind 2 -DCASE=2
// RUN: --unwind 2 -DCASE=3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.(heap-)?array-bounds-violated\.1\]
// A string in an object of nondet size, or at a nondet offset, with no zero
// byte left in its object is read past it (#1504).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern unsigned long __VERIFIER_nondet_ulong(void);

int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
#if CASE == 3
  char buf[8];
  memcpy(buf, "abcdefgh", 8);
  if (n >= 8)
    return 0;
  puts(buf + n);
#else
  if (n <= 5)
    return 0;
  char *s = malloc(n);
  if (!s)
    return 0;
  memcpy(s, "hello", 5); /* bytes 5..n-1 are indeterminate */
#if CASE == 1
  puts(s);
#else
  printf("%s\n", s);
#endif
  free(s);
#endif
  return 0;
}
