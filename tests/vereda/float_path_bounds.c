// RUN: --unwind 1
// RUN: --unwind 1 --fp2bv
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: \(1 check,
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  __VERIFIER_assume(x >= 10.0 && x <= 20.0);
  if (x < 9.0) __VERIFIER_assert(0);
  if (x >= 21.0) __VERIFIER_assert(0);
  __VERIFIER_assert(x != 0.0);
}
