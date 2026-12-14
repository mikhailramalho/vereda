// From #1160
// RUN: --k-induction --max-k-step 3 --invariant-witness %S/kinduction_witness_globals.yml
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
unsigned w, x;
void toggle(void) {
  w ^= 1U;
  x ^= 1U;
}
int main(void) {
  w = __VERIFIER_nondet_uint();
  x = w & 1U;
  for (; __VERIFIER_nondet_uint(); ) toggle();
  __VERIFIER_assert(x == (w & 1U));
  return 0;
}

// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
