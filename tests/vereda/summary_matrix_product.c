// Symbolic 8-bit input matrices with 32-bit product accumulators.
// The column loop is longer than the bound; its short reduction is unrolled.
// RUN: --unwind 4
// RUN: -m32 --unwind 4
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "matrix_product.h"
int main(void) {
  inputs();
  multiply();
  check_product();
}
