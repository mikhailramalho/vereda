// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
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
