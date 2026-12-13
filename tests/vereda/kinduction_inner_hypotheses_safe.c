// RUN: -m32 --k-induction --max-k-step 5 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 5 --no-summarize-array-loops
// EXPECT: Retrying with inner back-edge hypotheses
// EXPECT: Proved by k-induction at bound 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The reachable 0, 5, 1 cycle has gcd one.
// The cycle 2 -> 3 -> 4 -> 2 is unreachable. Three safe predecessor
// visits exclude it even when the arbitrary header starts at 4.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned x = 0;
    while (__VERIFIER_nondet_uint()) {
      __VERIFIER_assert(x != 4);
      x = x == 0 ? 5 : x == 5 ? 1 : x == 1 ? 0 : x == 2 ? 3 : x == 3 ? 4 : x == 4 ? 2 : 6;
    }
  }
}
