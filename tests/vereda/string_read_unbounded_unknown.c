// RUN: --unwind 2
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: a string read with no end
// A string whose only known zero byte ends an object of any size: whether
// it ends within the first bytes the walker reads is not known (#1504).
#include <stdio.h>
#include <stdlib.h>
extern unsigned long __VERIFIER_nondet_ulong(void);

int main(void) {
  unsigned long n = __VERIFIER_nondet_ulong();
  if (!n)
    return 0;
  char *s = malloc(n);
  if (!s)
    return 0;
  s[n - 1] = 0;
  puts(s);
  free(s);
  return 0;
}
