// RUN: -m32 --incremental-bmc --max-k-step 1
// RUN: -m64 --incremental-bmc --max-k-step 1
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: Summarised
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void __VERIFIER_assert(int);
// The sum acquires the top bit after one full period of the counter.
// Reusing the counter's period would lose reachable states.
int main(void) {
  unsigned sum = 0;
  for (unsigned i = 0;; ++i) {
    __VERIFIER_assert(i || !sum);
    sum += i;
  }
}
