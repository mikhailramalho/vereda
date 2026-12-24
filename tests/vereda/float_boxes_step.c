// RUN: --property unreach-call --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Solving inductive step k = 1\n.*Float boxes: refuted
// A filter with no bound on its loop. Boxes prove the inductive step: from
// any state in [-4, 4] the next one is in it too.
extern void reach_error(void);
extern void abort(void);
extern int __VERIFIER_nondet_int(void);
extern double __VERIFIER_nondet_double(void);
int main(void) {
  double a = 0, b = 0;
  while (__VERIFIER_nondet_int()) {
    double x = __VERIFIER_nondet_double();
    if (!(x >= -1.0 && x <= 1.0))
      return 0;
    if (!(a >= -4.0 && a <= 4.0)) {
      reach_error();
      abort();
    }
    b = a;
    a = 0.7 * b + x * 0.9 + 0.1 * x * x;
  }
  return 0;
}
