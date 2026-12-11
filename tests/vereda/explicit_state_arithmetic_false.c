// RUN: -m32 --max-k-step 4
// RUN: -m64 --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Explicit-state search exhausted
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned long state = 0;
  for (;;) {
    unsigned long input = __VERIFIER_nondet_ulong();
    if (input != 0 && input != 1) return 0;
    if (state + input == 3) __VERIFIER_assert(0);
    if (state == 0) state = 1; else state = 2;
  }
}
