// Nested/shadowed, address-backed and nonzero-offset holders stay unnamed.
// RUN: --unwind 2 --force-malloc-success
// RUN: -m32 --unwind 2 --force-malloc-success
// EXPECT-NOT: ^  (nested|backed|interior|copy) =
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
extern void inspect(int **);
int main(void) {
  int *p = malloc(2 * sizeof *p);
  {
    int *nested = p;
    int *copy = nested;
    __VERIFIER_assert(copy == p);
  }
  int *backed = p;
  inspect(&backed);
  int *interior = p + 1;
  int *copy = interior;
  __VERIFIER_assert(copy != interior);
}
