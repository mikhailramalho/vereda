// A double NaN widened to long double is known to be a NaN, but its bits
// are not (#606): natively the double's are any NaN's, so neither the long
// double's sign nor its significand is fixed, while the exponent is all
// ones and the integer bit set.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.assertion\.2\]
// EXPECT: FAILED +\[main\.assertion\.3\]
// EXPECT: FAILED +\[main\.assertion\.4\]
// EXPECT: FAILED +\[main\.assertion\.5\]
// EXPECT: Properties: 5 checked, 1 passed, 4 failed, 0 not checked
#include <stdint.h>
#include <string.h>
extern void __VERIFIER_assert(int);
union ld {
  long double x;
  struct {
    uint64_t sig;
    uint16_t se;
  } b;
};
double zero;
void init(void) { zero = 0.0; }
long double widen(double d) { return d; }
int main(void) {
  init();
  union ld u;
  memset(&u, 0, sizeof u);
  u.x = widen(zero / zero);
  __VERIFIER_assert((u.b.se & 0x7fff) == 0x7fff && u.b.sig >> 63 == 1);
  __VERIFIER_assert(u.b.sig == 0xc000000000000000ull);
  __VERIFIER_assert(u.b.sig != 0xc000000000000000ull);
  __VERIFIER_assert(u.b.se >> 15 == 0);
  __VERIFIER_assert(u.b.se >> 15 == 1);
  return 0;
}
