// cabs is hypot of the real and imaginary parts and carg is atan2 of the
// imaginary and real parts, in each precision (C17 7.3.8.1, 7.3.9.1). The
// parts go through volatile locals so that clang cannot fold the calls.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <complex.h>
#include <math.h>
// Older glibc (2.39 on CI's Ubuntu 24.04) defines CMPLX for GCC 4.7 or later
// only, and clang says it is GCC 4.2: these are glibc's definitions.
#ifndef CMPLX
#define CMPLX(x, y) __builtin_complex((double)(x), (double)(y))
#define CMPLXF(x, y) __builtin_complex((float)(x), (float)(y))
#define CMPLXL(x, y) __builtin_complex((long double)(x), (long double)(y))
#endif
extern void __VERIFIER_assert(int);

int main(void) {
  volatile double a = 3, b = 4, one = 1, zero = 0;
  volatile float c = 5, d = 12;
  volatile long double e = 8, f = 15;

  __VERIFIER_assert(cabs(CMPLX(a, b)) == 5);
  __VERIFIER_assert(cabs(CMPLX(-a, -b)) == 5);
  __VERIFIER_assert(cabsf(CMPLXF(c, d)) == 13);
  __VERIFIER_assert(cabsl(CMPLXL(e, f)) == 17);

  __VERIFIER_assert(carg(CMPLX(one, zero)) == 0);
  __VERIFIER_assert(carg(CMPLX(zero, one)) == M_PI_2);
  __VERIFIER_assert(carg(CMPLX(-one, zero)) == M_PI);
  __VERIFIER_assert(carg(CMPLX(-one, -zero)) == -M_PI);
  __VERIFIER_assert(cargf(CMPLXF(zero, one)) == (float)M_PI_2);
  __VERIFIER_assert(cargl(CMPLXL(zero, one)) > 1.57L && cargl(CMPLXL(zero, one)) < 1.58L);
  return 0;
}
