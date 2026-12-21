// RUN:
// RUN: --k-induction
// EXPECT: ^VERIFICATION FAILED$
// a + 2 may be b's address (or b + 2 a's) only in the free address order.
// The loop leaves a bound cut open at every bound, which never proves the
// assertion: a base case and the last bound are decided in the exact order.
#include <assert.h>
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int a[2], b[2];
int main(void) {
  assert((uintptr_t)(a + 2) != (uintptr_t)b && (uintptr_t)(b + 2) != (uintptr_t)a);
  while (__VERIFIER_nondet_int()) {}
  return 0;
}
