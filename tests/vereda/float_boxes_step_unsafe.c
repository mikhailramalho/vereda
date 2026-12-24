// RUN: --property unreach-call --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
// As float_boxes_step.c, but the state grows: past 4 after three inputs of 1.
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
    a = 2.0 * b + x;
  }
  return 0;
}
