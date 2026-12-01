// imaxabs gives the absolute value of an intmax_t (C17 7.8.2.1): for
// every value but INTMAX_MIN, whose absolute value is not representable.
// RUN: -m64
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <inttypes.h>

extern void __VERIFIER_assert(int);
extern long long __VERIFIER_nondet_longlong(void);

int main(void) {
  intmax_t x = __VERIFIER_nondet_longlong();
  if (x == INTMAX_MIN)
    return 0;
  intmax_t a = imaxabs(x);
  __VERIFIER_assert(a >= 0);
  __VERIFIER_assert(a == x || a == -x);
  __VERIFIER_assert(x >= 0 ? a == x : a == -x);
  return 0;
}
