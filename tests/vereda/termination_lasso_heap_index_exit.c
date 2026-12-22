// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED CHECK: non-termination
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
