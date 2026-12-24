// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Float boxes: refuted
// No box covers long double; the solver decides.
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x >= 0.0 && x <= 1.0);
  long double y = (long double)x * x + x;
  __VERIFIER_assert((double)y <= 2.0);
  return 0;
}
