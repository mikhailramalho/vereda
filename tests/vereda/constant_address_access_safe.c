// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Fixed addresses are compared and passed on, and only the object is written.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
static int private, *slot = &private;
int main(void) {
  int *p = __VERIFIER_nondet_int() ? slot : (int *)-4;
  if (p != (int *)-4 && p != (int *)1)
    *p = 1;
  if (private > 1)
    abort();
  return 0;
}
