// The second step checks s, but the base case has not reached its loop.
// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no witness
// EXPECT-NOT: value: .*s
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = 0;
  while (x < 100)
    x += __VERIFIER_nondet_uint() & 1;
  unsigned s = 0;
  while (__VERIFIER_nondet_uint()) {
    if (s != 0)
      ++s;
    if (s != 0)
      reach_error();
  }
}
