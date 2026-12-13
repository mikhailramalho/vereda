// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Both indices derive from one heap allocation. They cannot coincide.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned *a = malloc(2 * sizeof(*a));
  if (!a)
    return 0;
  unsigned i = __VERIFIER_nondet_uint() & 1;
  unsigned j = 1 - i;
  a[i] = 100;
  while (a[i] > 1) {
    --a[i];
    a[j] = 100;
  }
  free(a);
  return 0;
}
