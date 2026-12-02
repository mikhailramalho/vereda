// RUN: --dump-smt-only
// RUN: --dump-smt-only --fp2bv
// RUN: --dump-smt-only -DREAL=float -DNONDET=__VERIFIER_nondet_float
// RUN: --dump-smt-only --fp2bv -DREAL=float -DNONDET=__VERIFIER_nondet_float
// RUN: --dump-smt-only -DEXTENDED
// RUN: --dump-smt-only --fp2bv -DEXTENDED
// EXPECT: ^\(assert false\)\n\(check-sat\)
#ifdef EXTENDED
#define REAL long double
#define NONDET __VERIFIER_nondet_longdouble
#endif
#ifndef REAL
#define REAL double
#endif
#ifndef NONDET
#define NONDET __VERIFIER_nondet_double
#endif
extern REAL NONDET(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
REAL a, b;
__attribute__((noinline)) static void copy(REAL x) { a = x; b = x; }
int main(void) {
  REAL x = NONDET();
  copy(x);
  __VERIFIER_assume(a >= 0);
  if (a != b || !(a <= b) || !(a >= b)) reach_error();
}
