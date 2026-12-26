// x is 0 or 2 modulo 8, which is no linear fact, and a havocked x gives a
// counterexample to the inductive step at every k (the update is invertible).
// The base case never closes the loop: the run is UNKNOWN and writes no witness.
// RUN: -m32 --k-induction --property unreach-call --max-k-step 4 --witness -
// RUN: -m64 --k-induction --property unreach-call --max-k-step 4 --witness -
// EXPECT: Inductive step k = 4 inconclusive
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: entry_type
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x == 4)
      reach_error();
    x = 3 * x + 2;
  }
  return 0;
}
