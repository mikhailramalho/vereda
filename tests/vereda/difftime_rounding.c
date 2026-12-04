// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <fenv.h>
#include <limits.h>
#include <math.h>
#include <time.h>

extern void __VERIFIER_assert(int);

static void check(int mode) {
  volatile time_t hi = LONG_MAX, lo = LONG_MIN;
  __VERIFIER_assert(fesetround(mode) == 0);
  double zero = difftime(lo, lo);
  __VERIFIER_assert(zero == 0 && !!signbit(zero) == (mode == FE_DOWNWARD));
  __VERIFIER_assert(difftime(lo + 1, lo) == 1 && difftime(lo, lo + 1) == -1);

  if (sizeof(time_t) == 4) {
    __VERIFIER_assert(difftime(hi, lo) == 4294967295.0);
    __VERIFIER_assert(difftime(lo, hi) == -4294967295.0);
  } else {
    // 2^64 - 1 lies between the last double below 2^64 and 2^64.
    double positive = mode == FE_DOWNWARD || mode == FE_TOWARDZERO
                          ? 0x1.fffffffffffffp63 : 0x1p64;
    double negative = mode == FE_UPWARD || mode == FE_TOWARDZERO
                          ? -0x1.fffffffffffffp63 : -0x1p64;
    __VERIFIER_assert(difftime(hi, lo) == positive);
    __VERIFIER_assert(difftime(lo, hi) == negative);
    // At 2^53 + 1, round-to-nearest selects the even significand below it.
    volatile time_t halfway = (time_t)9007199254740993LL;
    __VERIFIER_assert(difftime(halfway, 0) ==
                      (mode == FE_UPWARD ? 9007199254740994.0 : 0x1p53));
    __VERIFIER_assert(difftime(0, halfway) ==
                      (mode == FE_DOWNWARD ? -9007199254740994.0 : -0x1p53));
  }
}

int main(void) {
  check(FE_TONEAREST);
  check(FE_TOWARDZERO);
  check(FE_UPWARD);
  check(FE_DOWNWARD);
}
