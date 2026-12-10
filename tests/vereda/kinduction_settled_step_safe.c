// main's loop has the first step, which evaluates only main's candidates;
// count's step, the second, walks main's loop as a transition and drops
// y in [0,4) (this __VERIFIER_assert does not stop the run). The first
// step's formula reads nothing at count's header, so it is not solved
// again, and the witness still gets its invariants, which the drop moved
// down the candidate list.
// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: Dropped loop invariant candidate %y.0 in \[0,4\)
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: (Solving inductive step[\s\S]*){4}
// EXPECT: \* 0ULL\) \+ 0ULL\)\) - 0ULL\)\) < 1ULL\)"
// EXPECT: \(\(unsigned long long\)z\)\)\)\) - 0ULL\)\) < 1ULL\)"
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
static void count(void) {
  int y = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(y < 3);
    y++;
  }
}
int main(void) {
  unsigned x = 0, z = 0;
  while (__VERIFIER_nondet_uint()) {
    ++x;
    ++z;
    if (x != z)
      reach_error();
  }
  count();
}
