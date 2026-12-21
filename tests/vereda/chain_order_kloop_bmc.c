// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// As chain_order_kloop.c, under incremental BMC: an open bound cut at
// every bound must not hide the failure up to the last bound.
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
