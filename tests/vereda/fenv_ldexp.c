// ldexp rounds a result that overflows or underflows in the mode fesetround
// set, as glibc does (C17 7.12.6.6), with the values a native run gives,
// first with the mode known, then with any of the four (#524).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <fenv.h>
#include <float.h>
#include <math.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

static const int modes[4] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
static const double big[4] = {-INFINITY, -INFINITY, -DBL_MAX, -DBL_MAX};
static const double small[4] = {0x1p-1073, 0x1p-1074, 0x1p-1073, 0x1p-1074};
static const float fbig[4] = {INFINITY, FLT_MAX, INFINITY, FLT_MAX};
static const long double lbig[4] = {-INFINITY, -INFINITY, -LDBL_MAX, -LDBL_MAX};

static void check(int i) {
  volatile double m1 = -1.0, h = 1.5;
  volatile float one = 1.0f;
  volatile long double lm1 = -1.0L;
  volatile int n = 1024, k = -1074, nf = 128, nl = 16384;
  fesetround(modes[i]);
  __VERIFIER_assert(ldexp(m1, n) == big[i]);
  __VERIFIER_assert(ldexp(h, k) == small[i]);
  __VERIFIER_assert(ldexpf(one, nf) == fbig[i]);
  __VERIFIER_assert(ldexpl(lm1, nl) == lbig[i]);
}

int main(void) {
  check(0);
  check(1);
  check(2);
  check(3);
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i < 4);
  check(i);
  return 0;
}
