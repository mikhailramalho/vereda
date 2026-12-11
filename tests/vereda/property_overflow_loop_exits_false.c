// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_OVERFLOW$
// EXPECT: FAILED.*arithmetic overflow on mul
// Exit phis must freeze each loop's registers before the next iteration
// rebinds them. The final product overflows for a = 131073 (#1410).
#include <stdlib.h>
#ifdef NATIVE
int __VERIFIER_nondet_int(void) { return 131073; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
void reach_error(void) { abort(); }
void __VERIFIER_assert(int cond) {
  if (!cond)
    reach_error();
}
volatile int sink;
int main(void) {
  int a = __VERIFIER_nondet_int(), d = 1, p = 1, q = 0, r = a, counter = 0;
  while (counter++ < 20) {
    __VERIFIER_assert(q == 0);
    __VERIFIER_assert(r == a);
    __VERIFIER_assert(d == p);
    if (r < d)
      break;
    d = 2 * d;
    p = 2 * p;
  }
  while (counter++ < 20) {
    __VERIFIER_assert(a == q + r);
    __VERIFIER_assert(d == p);
    if (p == 1)
      break;
    d = d / 2;
    p = p / 2;
    if (r >= d) {
      r = r - d;
      q = q + p;
    }
  }
  sink = d * q + r;
  return 0;
}
