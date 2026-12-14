// From #1160
// EXPECT: ^VERIFICATION SUCCESSFUL$
// RUN: --k-induction --max-k-step 3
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

// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
