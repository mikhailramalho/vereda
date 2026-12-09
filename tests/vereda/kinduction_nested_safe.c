// RUN: -m32 --k-induction --max-k-step 2 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step k = 2 inconclusive
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  while (__VERIFIER_nondet_uint())
    while (__VERIFIER_nondet_uint())
      __VERIFIER_assert(1);
}
