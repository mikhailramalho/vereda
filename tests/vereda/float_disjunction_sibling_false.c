// RUN: 
// RUN:  --fp2bv
// RUN:  -DSINGLE
// RUN:  --fp2bv -DSINGLE
// RUN:  -DEXTENDED
// RUN:  --fp2bv -DEXTENDED
// EXPECT: ^VERIFICATION FAILED$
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
  if (__VERIFIER_nondet_int()) __VERIFIER_assume(allowed(x));
  if (__builtin_isnan(x)) reach_error();
}
