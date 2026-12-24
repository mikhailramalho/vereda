// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 12 --no-summarize-array-loops
// EXPECT: Replaying inputs at a nested loop cut
// EXPECT: Checking bound k = 2$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A concrete continuation that finds no failure is not a proof.
// Finish checking the ordinary symbolic base, including the other paths.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), n = 0;
  if (x > 7) return 0;
  while (x) {
    while (x > 1 && n < 7)
      ++n;
    if (n == 8)
      reach_error();
    x >>= 1;
  }
}
