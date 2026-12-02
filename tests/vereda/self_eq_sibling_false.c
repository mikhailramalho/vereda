// RUN: 
// RUN:  --fp2bv
// RUN:  -DREAL=float -DNONDET=__VERIFIER_nondet_float
// RUN:  --fp2bv -DREAL=float -DNONDET=__VERIFIER_nondet_float
// RUN:  -DEXTENDED
// RUN:  --fp2bv -DEXTENDED
// EXPECT: ^VERIFICATION FAILED$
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
extern int __VERIFIER_nondet_int(void);
REAL a, b;
__attribute__((noinline)) static void copy(REAL x) { a = x; b = x; }
int main(void) {
  REAL x = NONDET();
  copy(x);
  if (__VERIFIER_nondet_int()) {
    __VERIFIER_assume(x >= 0);
    if (a != b) reach_error();
  } else {
    if (a != b) reach_error();
  }
}
