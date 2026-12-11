// main's loop has the first step, which evaluates only main's candidates and
// holds at bound 1. second's step, the second, drops a wrong interval
// candidate at second's header and is inconclusive at bound 1. Because the drop
// cannot affect main's step, main's step keeps its retained walk and solver
// across the candidate list change and resumes at bound 2 instead of walking
// afresh; witness invariants for main's loop are still exported.
// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: Dropped loop invariant candidate %y.0 in \[0,4\)
// EXPECT: Checking bound k = 2[\s\S]*Resuming inductive step at bound 2[\s\S]*Inductive step k = 2 holds[\s\S]*Resuming inductive step at bound 2
// EXPECT: Proved by k-induction at bound 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: \* 0ULL\) \+ 0ULL\)\) - 0ULL\)\) < 1ULL\)"
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
static unsigned st[2] = {0, 0};
static void second(void) {
  int y = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(y < 3);
    y++;
    if (st[1] == 3)
      reach_error();
    st[1] = st[0];
    st[0] = (st[0] == 2) ? 3 : ((st[0] ^ 1u) & 1u);
  }
}
int main(void) {
  unsigned x = 0, z = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned d = __VERIFIER_nondet_uint() & 7u;
    x += d;
    z += d;
    if (x != z)
      reach_error();
  }
  second();
}
