// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^((?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)|VERIFICATION SUCCESSFUL)$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
#include <stdlib.h>
int main(void) {
  size_t n = (size_t)-1 / sizeof(int) + 2;
  int *p = calloc(n, sizeof *p);
  if (!p)
    return 0;
  while (p[0] == 0)
    p[0] = 0;
  return 0;
}
