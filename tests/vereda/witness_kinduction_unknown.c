// x stays even, but a havocked odd x that reaches 101 satisfies the
// inductive step at every k (the xor and odd multiplier are invertible), and the base case
// never ends the loop: the run is UNKNOWN and writes no witness.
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
    if (x == 101)
      reach_error();
    x = 3 * (x ^ 2u);
  }
  return 0;
}
