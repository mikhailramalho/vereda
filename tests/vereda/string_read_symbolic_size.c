// RUN: --unwind 2 -DCASE=1
// RUN: --unwind 2 -DCASE=2
// RUN: --unwind 2 -DCASE=3
// RUN: --unwind 2 -DCASE=4
// RUN: --unwind 2 -DCASE=5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A string in an object of nondet size, or at a nondet offset, that ends
// in its object, or is read no further than a precision (#1504).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern unsigned long __VERIFIER_nondet_ulong(void);

int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
#if CASE == 4
  char buf[8];
  memcpy(buf, "abcdefg", 8);
  if (n >= 8)
    return 0;
  puts(buf + n);
#elif CASE == 5
  if (n <= 5 || n > 32)
    return 0;
  char *s = malloc(n);
  if (!s)
    return 0;
  memset(s, 'a', n - 1);
  s[n - 1] = 0;
  puts(s);
  free(s);
#else
  if (n <= 5)
    return 0;
  char *s = malloc(n);
  if (!s)
    return 0;
#if CASE == 3
  memcpy(s, "hello", 5);
  printf("%.5s\n", s);
#else
  memcpy(s, "hello", 6);
#if CASE == 1
  puts(s);
#else
  printf("%s\n", s);
#endif
#endif
  free(s);
#endif
  return 0;
}
