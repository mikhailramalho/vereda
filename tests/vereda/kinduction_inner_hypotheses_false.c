// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: Retrying with inner back-edge hypotheses
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The transition from 5 to 2 makes the bad cycle reachable.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned x = 0;
    while (__VERIFIER_nondet_uint()) {
      __VERIFIER_assert(x != 4);
      x = x == 0 ? 5 : x == 5 ? 2 : x == 2 ? 3 : x == 3 ? 4 : x == 4 ? 2 : 6;
    }
  }
}
