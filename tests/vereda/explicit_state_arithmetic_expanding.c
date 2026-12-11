// RUN: -m32 -DCASE=0 --max-k-step 2
// RUN: -m64 -DCASE=0 --max-k-step 2
// RUN: -m32 -DCASE=1 --max-k-step 2
// RUN: -m64 -DCASE=1 --max-k-step 2
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: Explicit-state search exhausted
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long state = 0;
  for (;;) {
    unsigned long input = __VERIFIER_nondet_ulong();
    if (input != 0 && input != 1) return 0;
#if CASE == 0
    ++state;
    __VERIFIER_assert(state + input >= state);
#else
    if (state + input == 2) __VERIFIER_assert(0);
    state = input;
#endif
  }
}
