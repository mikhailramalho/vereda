// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Inductive step division abstraction SAT; solving exact step
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    unsigned long x = __VERIFIER_nondet_ulong();
    unsigned long n = __VERIFIER_nondet_ulong();
    if (x > 100)
      continue;
    __VERIFIER_assert(i < 2 || x / 3 <= n);
  }
}
