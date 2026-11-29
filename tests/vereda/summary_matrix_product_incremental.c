// Incremental BMC ignores pragma bounds and eventually admits the full dot product.
// RUN: --max-k-step 9
// EXPECT-NOT: ^VERIFICATION UNKNOWN
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define INNER_PRAGMA
#include "matrix_product.h"
int main(void) {
  inputs();
  multiply();
  __VERIFIER_assert(c[0] == expected(0, 0));
}
