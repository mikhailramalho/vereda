// RUN: --dump-smt-only
// RUN: --dump-smt-only --fp2bv
// RUN: --dump-smt-only -DSINGLE
// RUN: --dump-smt-only --fp2bv -DSINGLE
// RUN: --dump-smt-only -DEXTENDED
// RUN: --dump-smt-only --fp2bv -DEXTENDED
// EXPECT: ^\(assert false\)\n\(check-sat\)
#if defined(EXTENDED)
#define REAL long double
#define NONDET __VERIFIER_nondet_longdouble
#elif defined(SINGLE)
#define REAL float
#define NONDET __VERIFIER_nondet_float
#else
#define REAL double
#define NONDET __VERIFIER_nondet_double
#endif
extern REAL NONDET(void);
extern void __VERIFIER_assume(int);
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
__attribute__((noinline)) static int allowed(REAL x) {
  return (x >= -10 && x <= -1) || (x >= 1 && x <= 10);
}
int main(void) {
  REAL x = NONDET();
  __VERIFIER_assume(allowed(x));
  if (__builtin_isnan(x) || x > 10 || x < -10) reach_error();
}
