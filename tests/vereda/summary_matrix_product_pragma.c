// The short reduction's pragma is a real bound in plain BMC.
// RUN: --unwind 4
// EXPECT: unwinding assertion loop
// EXPECT: ^VERIFICATION FAILED$
#define INNER_PRAGMA
#include "matrix_product.h"
int main(void) {
  inputs();
  multiply();
  __VERIFIER_assert(c[0] == expected(0, 0));
}
