// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.array-bounds-violated\.1\]
// A string read the walk cannot check to its end leaves the run UNKNOWN
// only where no check fails: the write past a later array does (#1504).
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
  int a[2];
  a[__VERIFIER_nondet_ulong() % 3] = 1;
  return a[0];
}
