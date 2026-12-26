// RUN: -m32 --incremental-bmc --max-k-step 1
// RUN: -m64 --incremental-bmc --max-k-step 1
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: Summarised
// EXPECT-NOT: VERIFICATION FAILED
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
int main(void) {
  for (unsigned i = 0;; ++i) {
    __VERIFIER_assume(i != 3);
    __VERIFIER_assert(i != 7);
  }
}
