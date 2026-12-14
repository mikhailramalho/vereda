// RUN: -m32 -DCASE=0 --max-k-step 2
// RUN: -m64 -DCASE=0 --max-k-step 2
// RUN: -m32 -DCASE=1 --max-k-step 2
// RUN: -m64 -DCASE=1 --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Explicit-state search exhausted 2 reachable states
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long state = 0;
  for (;;) {
    unsigned long input = __VERIFIER_nondet_ulong();
    if (input != 0 && input != 1) return 0;
#if CASE == 0
    if (state + input == 2) state = 0; else state = 1;
#else
    if (state - input < 2) state = 0; else state = 1;
#endif
    __VERIFIER_assert(state <= 1);
  }
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
