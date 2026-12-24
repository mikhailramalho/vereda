// The inner declaration cannot hide s before the while keyword.
// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no witness
// EXPECT: value: "\(s == 0ULL\)"
// EXPECT: type: loop_invariant
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned s = 0;
  while (__VERIFIER_nondet_uint()) {
    if (s != 0)
      ++s;
    if (s != 0)
      reach_error();
    {
      unsigned s = __VERIFIER_nondet_uint();
      (void)s;
    }
  }
}
