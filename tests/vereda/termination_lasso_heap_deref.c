// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: (repeated loop-header state|reachable closed recurrent set)
extern int __VERIFIER_nondet_int(void);
#include <stdlib.h>
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 0)
    return 0;
  unsigned *p = malloc(n * sizeof *p);
  if (!p)
    return 0;
  *p = 1;
  while (*p)
    *p ^= 2;
  free(p);
  return 0;
}
