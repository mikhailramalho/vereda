// glibc's __isnan, __isinf and __signbit and their float forms, which the
// isnan, isinf and signbit macros of an older glibc call: __isinf gives 1
// for +inf and -1 for -inf, __signbit the sign of a zero or a subnormal
// too. First for every value of a nondet argument, then for known values
// through volatile locals, which keep clang from folding the calls.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __isnan(double);
extern int __isnanf(float);
extern int __isinf(double);
extern int __isinff(float);
extern int __signbit(double);
extern int __signbitf(float);
extern double __VERIFIER_nondet_double(void);
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assert(__isnan(x) == (x != x));
  __VERIFIER_assert(__isinf(x) == (x == __builtin_inf()    ? 1
                                   : x == -__builtin_inf() ? -1
                                                           : 0));
  __VERIFIER_assert(__isnan(__builtin_nan("") + x));
  float f = __VERIFIER_nondet_float();
  __VERIFIER_assert(__isnanf(f) == (f != f));
  __VERIFIER_assert(__isinff(f) == (f == __builtin_inff()    ? 1
                                    : f == -__builtin_inff() ? -1
                                                             : 0));
  __VERIFIER_assume(x == x && f == f);
  __VERIFIER_assert(!__signbit(x) == !(__builtin_copysign(1.0, x) < 0));
  __VERIFIER_assert(!__signbitf(f) == !(__builtin_copysignf(1.0f, f) < 0));

  volatile double nz = -0.0, sub = -0x1p-1074, inf = __builtin_inf(),
                  big = 0x1.fffffffffffffp1023;
  __VERIFIER_assert(__signbit(nz) && !__signbit(-nz) && __signbit(sub) &&
                    !__signbit(big));
  __VERIFIER_assert(!__isnan(sub) && !__isinf(sub) && !__isinf(big) &&
                    __isinf(big + big) == 1);
  __VERIFIER_assert(__isinf(-inf) == -1 && __isnan(inf - inf) && !__isnan(inf));
  volatile float fz = -0.0f, fsub = -0x1p-149f, finf = __builtin_inff();
  __VERIFIER_assert(__signbitf(fz) && !__signbitf(-fz) && __signbitf(fsub) &&
                    !__signbitf(-fsub));
  __VERIFIER_assert(!__isnanf(fsub) && !__isinff(fsub) &&
                    __isinff(-finf) == -1 && __isnanf(finf * 0));
  return 0;
}
