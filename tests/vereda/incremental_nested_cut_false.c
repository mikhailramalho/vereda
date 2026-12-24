// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 12 --no-summarize-array-loops
// EXPECT: Replaying inputs at a nested loop cut
// EXPECT-NOT: Checking bound k = 2$
// EXPECT: ^FALSE_REACH$
// Both loops are cut on the first visit. A model of the inner cut
// suffices to reach the post-loop check in a concrete continuation.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), n = 0;
  while (x) {
    while (x > 1 && n < 7)
      ++n;
    if (n == 7)
      reach_error();
    ++x;
  }
}
