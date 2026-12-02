// sin and cos (C17 7.12.4.6, 7.12.4.5, F.10.1) within one ulp of glibc's
// results up to 2^20 pi/2, where the reduction is exact; past it they are
// only bounded by 1. sin keeps the sign of a zero and gives back a
// subnormal, and both give NaN for an infinity. Known values through
// volatile locals, then the bound loop-floats-scientific-comp's loop5
// relies on, for every finite nondet argument.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern double sin(double);
extern double cos(double);
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static int near(double r, double lo, double hi) { return r >= lo && r <= hi; }
int main(void) {
  volatile double one = 1, half = 0.5, three = 3, hundred = 100, e5 = 1e5,
                  mega = 1e6;
  volatile double pi = 0x1.921fb54442d18p+1, huge = 1e300, tiny = 0x1p-1074,
                  nz = -0.0;
  volatile double inf = __builtin_inf(), nan = __builtin_nan("");
  __VERIFIER_assert(near(sin(one), 0x1.aed548f090cedp-1, 0x1.aed548f090cefp-1));
  __VERIFIER_assert(near(cos(one), 0x1.14a280fb5068bp-1, 0x1.14a280fb5068dp-1));
  __VERIFIER_assert(
      near(sin(-half), -0x1.eaee8744b05f1p-2, -0x1.eaee8744b05efp-2));
  __VERIFIER_assert(
      near(cos(half), 0x1.c1528065b7d4fp-1, 0x1.c1528065b7d51p-1));
  __VERIFIER_assert(
      near(sin(three), 0x1.210386db6d55ap-3, 0x1.210386db6d55cp-3));
  __VERIFIER_assert(
      near(cos(three), -0x1.fae04be85e5d3p-1, -0x1.fae04be85e5d1p-1));
  __VERIFIER_assert(
      near(sin(hundred), -0x1.03425b78c4db9p-1, -0x1.03425b78c4db7p-1));
  __VERIFIER_assert(
      near(cos(-hundred), 0x1.b981dbf665fdep-1, 0x1.b981dbf665fep-1));
  __VERIFIER_assert(near(sin(e5), 0x1.24daa9c527e95p-5, 0x1.24daa9c527e97p-5));
  __VERIFIER_assert(
      near(cos(e5), -0x1.ffac3841b3da8p-1, -0x1.ffac3841b3da6p-1));
  __VERIFIER_assert(
      near(sin(mega), -0x1.6664b2568d868p-2, -0x1.6664b2568d866p-2));
  __VERIFIER_assert(
      near(cos(mega), 0x1.df9df9906d32bp-1, 0x1.df9df9906d32dp-1));
  __VERIFIER_assert(
      near(sin(pi), 0x1.1a62633145c06p-53, 0x1.1a62633145c08p-53));
  __VERIFIER_assert(near(cos(pi), -1, -0x1.fffffffffffffp-1));
  __VERIFIER_assert(near(sin(huge), -1, 1) && near(cos(huge), -1, 1));
  double r = sin(nz);
  __VERIFIER_assert(r == 0 && __builtin_signbit(r) && sin(tiny) == tiny &&
                    cos(tiny) == 1);
  __VERIFIER_assert(cos(nz) == 1 && sin(inf) != sin(inf) &&
                    cos(-inf) != cos(-inf));
  __VERIFIER_assert(sin(nan) != sin(nan) && cos(nan) != cos(nan));

  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x == x && x != __builtin_inf() && x != -__builtin_inf());
  __VERIFIER_assert(__builtin_isgreaterequal(sin(x), -1.0));
  __VERIFIER_assert(__builtin_islessequal(cos(x), 1.0));
  return 0;
}
