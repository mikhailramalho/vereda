// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: Summarised
// EXPECT-NOT: VERIFICATION FAILED
extern void reach_error(void);
extern void __VERIFIER_assume(int);
// The guard holds at the proposed target, but fails on the way there.
int main(void) {
  unsigned i = 0;
  for (;;) {
    __VERIFIER_assume(i != 50);
    if (++i == 100000)
      reach_error();
  }
}
