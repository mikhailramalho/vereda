// RUN: --k-induction --max-k-step 3 --invariant-witness %S/kinduction_witness_nonlinear.yml
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate Boolean
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned w = __VERIFIER_nondet_uint(), x = w & 1U;
  while (__VERIFIER_nondet_uint()) {
    w ^= 1U;
    x ^= 1U;
  }
  __VERIFIER_assert(x == (w & 1U));
  return 0;
}
