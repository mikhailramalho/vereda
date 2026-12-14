// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: Retrying with inner back-edge hypotheses
// EXPECT: Proved by k-induction at bound 1
// EXPECT: urem 5 in
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The checked residue of the 0, 5 cycle excludes the bad cycle at k = 1.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned x = 0;
    while (__VERIFIER_nondet_uint()) {
      __VERIFIER_assert(x != 4);
      x = x == 0 ? 5 : x == 5 ? 0 : x == 2 ? 3 : x == 3 ? 4 : x == 4 ? 2 : 6;
    }
  }
}
