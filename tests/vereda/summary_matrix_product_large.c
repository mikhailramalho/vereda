// Preserve an unbounded configuration for performance CI: a lost summary
// still finishes with the same verdict, but walks 131072 output cells.
// RUN: --no-incremental-bmc
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define COLS 65536
#include "matrix_product.h"
int main(void) {
  inputs();
  multiply();
  __VERIFIER_assert(c[0] == expected(0, 0));
  __VERIFIER_assert(c[COLS + 3] == expected(1, 3));
}
