// glibc's __fpclassify, __fpclassifyf and __fpclassifyl, which the
// fpclassify macro of an older glibc calls, give FP_NAN 0, FP_INFINITE 1,
// FP_ZERO 2, FP_SUBNORMAL 3 and FP_NORMAL 4. For every nondet double and
// float (a double's subnormals are normal as long doubles), then for the
// boundaries of each format through volatile locals.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __fpclassify(double);
extern int __fpclassifyf(float);
extern int __fpclassifyl(long double);
extern double __VERIFIER_nondet_double(void);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  double a = __builtin_fabs(x);
  int c = x != x                 ? 0
          : a == __builtin_inf() ? 1
          : a == 0               ? 2
          : a < 0x1p-1022        ? 3
                                 : 4;
  __VERIFIER_assert(__fpclassify(x) == c);
  __VERIFIER_assert(__fpclassifyl(x) == (c == 3 ? 4 : c));
  float f = __VERIFIER_nondet_float();
  float b = __builtin_fabsf(f);
  __VERIFIER_assert(__fpclassifyf(f) == (f != f                  ? 0
                                         : b == __builtin_inff() ? 1
                                         : b == 0                ? 2
                                         : b < 0x1p-126f         ? 3
                                                                 : 4));

  volatile double max = 0x1.fffffffffffffp1023, dmin = 0x1p-1022, one = 1,
                  nz = -0.0;
  __VERIFIER_assert(__fpclassify(max + max) == 1 && __fpclassify(max) == 4 &&
                    __fpclassify(one) == 4);
  __VERIFIER_assert(__fpclassify(dmin) == 4 && __fpclassify(dmin / 2) == 3 &&
                    __fpclassify(nz) == 2);
  __VERIFIER_assert(__fpclassify(-dmin * 0x1p-52) == 3 &&
                    __fpclassify(0 * (max + max)) == 0);
  volatile float fmax = 0x1.fffffep127f, fmin = 0x1p-126f;
  __VERIFIER_assert(__fpclassifyf(fmax) == 4 && __fpclassifyf(fmax * 2) == 1 &&
                    __fpclassifyf(fmin) == 4);
  __VERIFIER_assert(__fpclassifyf(-fmin * 0x1p-23f) == 3 &&
                    __fpclassifyf(0x1.fffffcp-127f + fmin * 0) == 3);
  volatile long double lmin = 0x1p-16382L, lmax = 0x1.fffffffffffffffep16383L,
                       lz = -0.0L;
  __VERIFIER_assert(__fpclassifyl(lmin) == 4 && __fpclassifyl(lmin / 2) == 3 &&
                    __fpclassifyl(lmin * 0x1p-63L) == 3);
  __VERIFIER_assert(__fpclassifyl(lmax) == 4 && __fpclassifyl(lmax * 2) == 1 &&
                    __fpclassifyl(lz) == 2);
  __VERIFIER_assert(__fpclassifyl(0 * (lmax * 2)) == 0);
  return 0;
}
