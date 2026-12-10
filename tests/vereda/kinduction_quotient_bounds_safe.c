// RUN: -m32 --k-induction --max-k-step 3 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 3 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Inductive step division abstraction UNSAT
// EXPECT: Proved by k-induction
// EXPECT-NOT: Inductive step division abstraction SAT;
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    unsigned long x = __VERIFIER_nondet_ulong();
    unsigned long n = __VERIFIER_nondet_ulong();
    if (x > n)
      continue;
    __VERIFIER_assert(x / 3 <= n);
  }
}
