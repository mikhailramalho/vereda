// An incomplete inner reduction must not be used to construct an array lambda.
// RUN: --unwind 2
// RUN: --unwind 4 --unwindsetname multiply:0:2
// EXPECT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
#include "matrix_product.h"
int main(void) {
  inputs();
  multiply();
  __VERIFIER_assert(c[0] == expected(0, 0));
}
