// Converting a long double to double or float rounds in the mode
// fesetround set, with the values a native run (gcc -O0) gives, first with
// the mode known, so that the conversions fold, then with any of the four
// (#524).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <fenv.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

static const int modes[4] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
static const double up[4] = {0x1.5555555555555p-2, 0x1.5555555555555p-2, 0x1.5555555555556p-2,
                             0x1.5555555555555p-2};
static const double down[4] = {-0x1.5555555555555p-2, -0x1.5555555555556p-2,
                               -0x1.5555555555555p-2, -0x1.5555555555555p-2};
static const float fup[4] = {0x1.555556p-2f, 0x1.555554p-2f, 0x1.555556p-2f, 0x1.555554p-2f};
static const float fdown[4] = {-0x1.555556p-2f, -0x1.555556p-2f, -0x1.555554p-2f,
                               -0x1.555554p-2f};

static void check(int i) {
  volatile long double third = 0x1.5555555555555554p-2L, minus = -0x1.5555555555555554p-2L;
  fesetround(modes[i]);
  double a = third, b = minus;
  float c = third, d = minus;
  __VERIFIER_assert(a == up[i]);
  __VERIFIER_assert(b == down[i]);
  __VERIFIER_assert(c == fup[i]);
  __VERIFIER_assert(d == fdown[i]);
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
