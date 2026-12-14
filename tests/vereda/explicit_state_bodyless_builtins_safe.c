// RUN: -m32 --property unreach-call --max-k-step 4
// RUN: -m64 --property unreach-call --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  while (1) {
    int input = __VERIFIER_nondet_int();
    __VERIFIER_assume(input == 0 || input == 1);
    __VERIFIER_assert(input == 0 || input == 1);
  }
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
