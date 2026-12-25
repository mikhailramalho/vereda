// RUN: -m32 --property-file %S/properties/valid-memsafety.prp --k-induction
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The waiting calls hold only the address of a local, at any depth.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
static void walk(int *a, int n) {
  if (n <= 0)
    return;
  *a = n;
  walk(a, n - 1);
}
int main(void) {
  int x = 0;
  walk(&x, __VERIFIER_nondet_int());
  return 0;
}
