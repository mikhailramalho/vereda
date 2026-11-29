// A real post-product failure must be reached, rather than an unwind failure.
// RUN: --unwind 4
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION FAILED$
#include "matrix_product.h"
extern void __VERIFIER_assume(int);
int main(void) {
  inputs();
  __VERIFIER_assume(a[0] == 1 && b[0] == 2);
  multiply();
  __VERIFIER_assert(c[0] == expected(0, 0) + 1);
}
