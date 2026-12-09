// A real violation still comes from the reachable base case.
// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: violation_sequence
// EXPECT-NOT: loop_invariant
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned s = 0;
  while (__VERIFIER_nondet_uint()) {
    if (s == 0)
      ++s;
    if (s != 0)
      reach_error();
  }
}
