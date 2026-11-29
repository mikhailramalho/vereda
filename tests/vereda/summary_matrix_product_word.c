// Full-width unsigned matrices exercise modular multiply/add in the reduction.
// RUN: --unwind 4
// RUN: -m32 --unwind 4
// EXPECT: Summarised 1 array loop\(s\)
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define MATRIX_INPUT unsigned
#include "matrix_product.h"
int main(void) {
  inputs();
  multiply();
  check_product();
}
