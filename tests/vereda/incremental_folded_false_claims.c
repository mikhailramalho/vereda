// RUN: -m32 --multi-property --incremental-bmc --max-k-step 9 --folded-term-budget 0 --no-summarize-array-loops
// RUN: -m64 --multi-property --incremental-bmc --max-k-step 9 --folded-term-budget 0 --no-summarize-array-loops
// EXPECT: Resuming main
// EXPECT: SUCCESS\s+\[main.assertion.1\]
// EXPECT: FAILED\s+\[main.assertion.2\]
// EXPECT: FAILED\s+\[main.assertion.3\]
// EXPECT: ^VERIFICATION FAILED$
// All three checks fold to false at the first bound. The two later
// violations must still refer to the original slots after resumption.
extern void __VERIFIER_assert(int);
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    __VERIFIER_assert(i != 12);
    __VERIFIER_assert(i != 5);
    __VERIFIER_assert(i != 6);
  }
}
