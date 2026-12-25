// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT: Branching float boxes: refuted
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Either sign of the polynomial fits the bounds.
extern void reach_error(void);
extern double __VERIFIER_nondet_double(void);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int(), m = __VERIFIER_nondet_int();
  double x = __VERIFIER_nondet_double();
  if (!(x >= -3.0 && x <= 3.0))
    return 0;
  double s = x - x * x * x / 6.0 + x * x * x * x * x / 120.0;
  if (n > m)
    s = -s;
  if (n & 1)
    s *= 0.5;
  if (s > 2.2 || s < -2.2)
    reach_error();
}
