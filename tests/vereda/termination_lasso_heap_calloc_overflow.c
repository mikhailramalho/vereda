// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^(UNKNOWN|TRUE)$
// EXPECT-NOT: FALSE_TERMINATION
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
