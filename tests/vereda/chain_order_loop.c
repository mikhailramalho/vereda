// RUN: -m32
// RUN: -m64
// RUN: -m64 --k-induction
// EXPECT: ^VERIFICATION FAILED$
// &a < &b holds in the chain order, not in the free order: an open bound
// cut at every bound must not hide the failure up to the last bound.
#include <assert.h>
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int a, b;
int main(void) {
  assert((uintptr_t)&a < (uintptr_t)&b);
  int x = 0;
  while (__VERIFIER_nondet_int()) x++;
  return 0;
}
