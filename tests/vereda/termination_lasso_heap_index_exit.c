// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^TRUE$
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
#include <stdlib.h>
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 5)
    return 0;
  int *a = calloc(n, sizeof *a);
  if (!a)
    return 0;
  int i = 0;
  while (!a[i]) {
    a[i] = 1;
    i = (i + 1) % n;
  }
  free(a);
  return 0;
}
