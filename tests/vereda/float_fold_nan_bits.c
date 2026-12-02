// The bits of a NaN the walk folds are still any NaN's (#590): the fold
// does not pick APFloat's or the host's, so an assertion on specific bits
// fails, while the exponent and a nonzero significand are certain.
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main\.assertion\.2\]
// EXPECT: FAILED +\[main\.assertion\.3\]
// EXPECT: Properties: 3 checked, 1 passed, 2 failed, 0 not checked
#include <string.h>
extern void __VERIFIER_assert(int);
double zero;
void init(void) { zero = 0.0; }
int main(void) {
  init();
  double r = zero / zero;
  unsigned long long u;
  memcpy(&u, &r, sizeof u);
  __VERIFIER_assert((u & 0x7ff0000000000000ull) == 0x7ff0000000000000ull &&
                    (u & 0xfffffffffffffull) != 0);
  __VERIFIER_assert(u == 0x7ff8000000000000ull);
  __VERIFIER_assert(u == 0xfff8000000000000ull);
  return 0;
}
