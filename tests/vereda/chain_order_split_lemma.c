// RUN: -m32 --incremental-solver
// EXPECT: ^VERIFICATION FAILED$
// The joined claim splits over five incoming paths. Each is UNSAT under the
// chain order only, so the lemma the split asserts must not outlive the
// release of the chain order, which rechecks the claim in the free order.
#include <assert.h>
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int a, b;
volatile int sink;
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
  for (int i = 0; i < 3; i++) {
    if (__VERIFIER_nondet_int()) { sink = 1; goto L; }
    if (__VERIFIER_nondet_int()) { sink = 2; goto L; }
    if (__VERIFIER_nondet_int()) { sink = 3; goto L; }
    if (__VERIFIER_nondet_int()) { sink = 4; goto L; }
    if (__VERIFIER_nondet_int()) { sink = 5; goto L; }
    continue;
  L:;
    int s = __VERIFIER_nondet_int();
    int ok = (s == 99) | (i != 0) | ((uintptr_t)&a < (uintptr_t)&b);
    if (!ok) assert(0);
  }
  return 0;
}
