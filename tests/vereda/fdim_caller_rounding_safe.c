// RUN: -m32 --unwind 5
// RUN: -m64 --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// fdim's only rounded operation is a positive subtraction. Check halfway,
// overflow, exact subnormal differences, domain and fixed positive zero.
#include <fenv.h>
extern double fdim(double, double);
extern void __VERIFIER_assert(int);
int main(void) {
  const int modes[4] = {FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO};
  const unsigned long long half[4] = {
      0x3ff0000000000000ULL, 0x3fefffffffffffffULL, 0x3ff0000000000000ULL,
      0x3fefffffffffffffULL};
  const unsigned long long over[4] = {
      0x7ff0000000000000ULL, 0x7fefffffffffffffULL, 0x7ff0000000000000ULL,
      0x7fefffffffffffffULL};
  volatile double one = 1, tiny = 0x1p-54, big = 0x1.fffffffffffffp1023;
  volatile double normal = 0x1p-1022, sub = 0x1p-1074;
  volatile double nan = __builtin_nan(""), inf = __builtin_inf();
  for (unsigned i = 0; i < 4; ++i) {
    fesetround(modes[i]);
    union {
      double f;
      unsigned long long u;
    } a = {.f = fdim(one, tiny)}, b = {.f = fdim(big, -big)},
      c = {.f = fdim(normal, sub)}, z = {.f = fdim(-0.0, 0.0)};
    __VERIFIER_assert(a.u == half[i]);
    __VERIFIER_assert(b.u == over[i]);
    __VERIFIER_assert(c.u == 0x000fffffffffffffULL && z.u == 0);
    __VERIFIER_assert(fdim(sub, 0) == sub && fdim(one, one) == 0);
    __VERIFIER_assert(fdim(inf, inf) == 0 && __builtin_isnan(fdim(nan, one)));
    __VERIFIER_assert(fegetround() == modes[i]);
  }
}
