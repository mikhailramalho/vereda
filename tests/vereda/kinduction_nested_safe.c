// RUN: -m32 --k-induction --max-k-step 2 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 2 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: k-induction needs a constant bound for the inner loop
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  while (__VERIFIER_nondet_uint())
    while (__VERIFIER_nondet_uint())
      __VERIFIER_assert(1);
}
