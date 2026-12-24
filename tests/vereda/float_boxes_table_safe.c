// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Float boxes: refuted
// Splitting the input fixes the index into a constant table.
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static const double T[5] = {0.0, 0.3, 0.6, 0.8, 1.0};
int main(void) {
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x >= 0 && x <= 3.9);
  int i = x;
  double r = T[i] + (x - i) * (T[i + 1] - T[i]);
  __VERIFIER_assert(r >= -0.1 && r <= 1.1);
  return 0;
}
