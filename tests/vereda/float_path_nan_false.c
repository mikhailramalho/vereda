// RUN: --unwind 1
// RUN: --unwind 1 --fp2bv
// EXPECT: ^VERIFICATION FAILED$
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assert(int);
int main(void) {
  double x = __VERIFIER_nondet_double();
  if (!(x < 1.0) && x != x) __VERIFIER_assert(0);
}
