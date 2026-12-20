// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// RUN: -m32 --property termination --max-k-step 9 -DZEROED
// RUN: -m64 --property termination --max-k-step 9 -DZEROED
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
#include <stdlib.h>
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 3 || n > 7)
    return 0;
#ifdef ZEROED
  int *a = calloc(n, sizeof *a);
#else
  int *a = malloc(n * sizeof *a);
#endif
  if (!a)
    return 0;
  for (int i = 0; i < n - 1; ++i)
    a[i] = i + 1;
#ifndef ZEROED
  a[n - 1] = 0;
#endif
  int i = 0;
  while (i >= 0 && i < n)
    i = a[i];
  free(a);
  return 0;
}
