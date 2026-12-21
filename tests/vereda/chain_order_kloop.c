// RUN: -m32 --k-induction
// RUN: -m64 --k-induction
// EXPECT: ^VERIFICATION FAILED$
// &a < &b holds in the chain order, not in the free order. The assertion
// in the first iteration of an endless loop must fail in the base case,
// not be taken as proved there before the inductive step.
#include <assert.h>
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int a, b;
int main(void) {
  uintptr_t pa = (uintptr_t)&a, pb = (uintptr_t)&b;
  int i = 0;
  while (__VERIFIER_nondet_int()) {
    assert(i > 0 || pa < pb);
    i = 1;
  }
  return 0;
}
