// Incremental BMC ignores pragma bounds and eventually admits the full dot product.
// RUN: -m64 --max-k-step 4
// RUN: -m32 --max-k-step 4
// EXPECT-NOT: ^VERIFICATION UNKNOWN
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define INNER_PRAGMA
#include "matrix_product.h"
int main(void) {
  inputs();
  multiply();
  __VERIFIER_assert(c[0 * COLS + 0] == expected(0, 0));
  __VERIFIER_assert(c[0 * COLS + 1] == expected(0, 1));
  __VERIFIER_assert(c[0 * COLS + 2] == expected(0, 2));
  __VERIFIER_assert(c[0 * COLS + 3] == expected(0, 3));
  __VERIFIER_assert(c[0 * COLS + 4] == expected(0, 4));
  __VERIFIER_assert(c[0 * COLS + 5] == expected(0, 5));
  __VERIFIER_assert(c[0 * COLS + 6] == expected(0, 6));
  __VERIFIER_assert(c[0 * COLS + 7] == expected(0, 7));
  __VERIFIER_assert(c[1 * COLS + 0] == expected(1, 0));
  __VERIFIER_assert(c[1 * COLS + 1] == expected(1, 1));
  __VERIFIER_assert(c[1 * COLS + 2] == expected(1, 2));
  __VERIFIER_assert(c[1 * COLS + 3] == expected(1, 3));
  __VERIFIER_assert(c[1 * COLS + 4] == expected(1, 4));
  __VERIFIER_assert(c[1 * COLS + 5] == expected(1, 5));
  __VERIFIER_assert(c[1 * COLS + 6] == expected(1, 6));
  __VERIFIER_assert(c[1 * COLS + 7] == expected(1, 7));
}
