// lrint and lround with the 32-bit long of -m32: a result just past
// LONG_MAX or below LONG_MIN gives LONG_MIN, as glibc on i386 does, and
// LONG_MIN itself is in range.
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <limits.h>
extern long lrint(double);
extern long lround(double);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile double top = 2147483647.0, over = 2147483647.5, low = -2147483648.5,
                  low4 = -2147483648.4;
  __VERIFIER_assert(lrint(top) == LONG_MAX && lround(top) == LONG_MAX);
  __VERIFIER_assert(lrint(over) == LONG_MIN && lround(over) == LONG_MIN &&
                    lround(top + 1) == LONG_MIN);
  __VERIFIER_assert(lrint(low) == LONG_MIN && lround(low) == LONG_MIN &&
                    lround(low4) == LONG_MIN);
  __VERIFIER_assert(lround(-top) == -LONG_MAX &&
                    lrint(top - 0.5) == 2147483646);
  return 0;
}
