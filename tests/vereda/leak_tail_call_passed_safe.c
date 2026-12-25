// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --k-induction
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Every waiting call holds the block it passes on, at any depth.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
static void fill(int *a, int i, int n) {
  if (i >= n)
    return;
  a[i & 3] = i;
  fill(a, i + 1, n);
}
int main(void) {
  int *a = malloc(4 * sizeof(int));
  if (!a)
    return 0;
  fill(a, 0, __VERIFIER_nondet_int());
  free(a);
  return 0;
}
