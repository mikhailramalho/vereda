// modff (C17 7.12.6.12, F.10.3.12) splits a value into its integral part
// and its fraction, both with the value's sign: the fraction of -3 is -0,
// an infinity's fraction is a zero of its sign, and both parts of a NaN are
// NaN. Clang emits llvm.modf.f32; known values go through volatile locals
// so that it cannot fold the calls, then every finite nondet float.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <math.h>
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  volatile float m3 = -3.0f, p25 = 2.5f, m25 = -2.5f, pi = 3.14159265f,
                 inf = INFINITY, nan = NAN;
  float i, f;

  f = modff(m3, &i);
  __VERIFIER_assert(f == 0 && signbit(f) && i == -3.0f);
  f = modff(p25, &i);
  __VERIFIER_assert(f == 0.5f && i == 2.0f);
  f = modff(m25, &i);
  __VERIFIER_assert(f == -0.5f && i == -2.0f);
  f = modff(pi, &i);
  __VERIFIER_assert(f == 0x1.21fb6p-3f && i == 3.0f);
  f = modff(inf, &i);
  __VERIFIER_assert(f == 0 && !signbit(f) && i == inf);
  f = modff(-inf, &i);
  __VERIFIER_assert(f == 0 && signbit(f) && i == -inf);
  f = modff(nan, &i);
  __VERIFIER_assert(isnan(f) && isnan(i));

  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(isfinite(x));
  f = modff(x, &i);
  __VERIFIER_assert(f + i == x && fabsf(f) < 1 && i == truncf(x) && signbit(f) == signbit(x));
  return 0;
}
