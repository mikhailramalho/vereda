// RUN: -m32
// RUN: -m32 --k-induction
// EXPECT: ^VERIFICATION FAILED$
// a + 2 may be b's address (or b + 2 a's) only in the free address order.
// The loop leaves a bound cut open at every bound, which never proves the
// assertion: a base case and the last bound are decided in the exact order.
#include <assert.h>
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int a[2], b[2];
int g0, g1, g2, g3, g4, g5, g6, g7, g8, g9, g10, g11, g12, g13, g14, g15, g16, g17, g18, g19, g20, g21, g22, g23, g24, g25, g26, g27, g28, g29, g30, g31;
// Observe 32 more addresses: below one per pointer bit (-m32), all are
// decided in the exact order at once and the chain order is never tried.
static void pad(void) {
  if ((uintptr_t)&g0 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g1 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g2 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g3 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g4 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g5 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g6 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g7 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g8 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g9 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g10 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g11 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g12 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g13 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g14 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g15 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g16 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g17 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g18 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g19 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g20 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g21 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g22 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g23 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g24 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g25 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g26 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g27 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g28 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g29 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g30 == 0x2000) __VERIFIER_nondet_int();
  if ((uintptr_t)&g31 == 0x2000) __VERIFIER_nondet_int();
}
int main(void) {
  pad();
  assert((uintptr_t)(a + 2) != (uintptr_t)b && (uintptr_t)(b + 2) != (uintptr_t)a);
  while (__VERIFIER_nondet_int()) {}
  return 0;
}
