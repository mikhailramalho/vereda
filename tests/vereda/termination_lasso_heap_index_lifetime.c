// RUN: -m32 --property termination --max-k-step 9 -DRELEASE
// RUN: -m64 --property termination --max-k-step 9 -DRELEASE
// RUN: -m32 --property termination --max-k-step 9 -DESCAPE
// RUN: -m64 --property termination --max-k-step 9 -DESCAPE
// RUN: -m32 --property termination --max-k-step 9 -DUNWRITTEN
// RUN: -m64 --property termination --max-k-step 9 -DUNWRITTEN
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
#include <stdlib.h>
int *escaped;
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 0 || n > 6)
    return 0;
  int *a = malloc(n * sizeof *a);
  if (!a)
    return 0;
#ifndef UNWRITTEN
  a[n - 1] = 1;
#endif
#ifdef RELEASE
  free(a);
#elif defined(ESCAPE)
  escaped = a;
#endif
  while (a[n - 1])
    a[n - 1] = 1;
  return 0;
}
