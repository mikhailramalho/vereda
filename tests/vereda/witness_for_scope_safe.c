// A for initializer is not in scope before the loop keyword.
// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: content: \[\]
// EXPECT-NOT: loop_invariant
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  for (unsigned i = 0; i < 100; ++i) {
    if (__VERIFIER_nondet_uint() && i >= 100)
      reach_error();
  }
}
