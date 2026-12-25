// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// A write through a failed mapping's address.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
static int private, *slot = &private;
int main(void) {
  int *p = __VERIFIER_nondet_int() ? slot : (int *)-4;
  *p = 1;
  return 0;
}
