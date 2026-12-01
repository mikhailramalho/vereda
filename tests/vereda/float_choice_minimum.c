// Comparisons through a floating minimum preserve NaN behavior.
// RUN:
// RUN: --fp2bv
// RUN: -DSINGLE
// RUN: -DSINGLE --fp2bv
// RUN: -DEXTENDED
// RUN: -DEXTENDED --fp2bv
// EXPECT: \(0 checks,
// EXPECT: ^VERIFICATION SUCCESSFUL$
#ifdef SINGLE
#define REAL float
extern REAL __VERIFIER_nondet_float(void);
#define NONDET __VERIFIER_nondet_float
#elif defined(EXTENDED)
#define REAL long double
extern REAL __VERIFIER_nondet_longdouble(void);
#define NONDET __VERIFIER_nondet_longdouble
#else
#define REAL double
extern REAL __VERIFIER_nondet_double(void);
#define NONDET __VERIFIER_nondet_double
#endif
extern void reach_error(void);
__attribute__((noinline)) REAL minimum(REAL x, REAL y) { return x < y ? x : y; }
int main(void) {
  REAL x = NONDET(), y = NONDET();
  if (minimum(x, y) > x) reach_error();
}
