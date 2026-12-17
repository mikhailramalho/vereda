// RUN: -m32 --k-induction --max-k-step 5 --property unreach-call
// RUN: -m64 --k-induction --max-k-step 5 --property unreach-call
// EXPECT: Deferring inductive step while the base reaches a recursion cut
// EXPECT: Proved by k-induction at bound 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: k-induction through recursion
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static unsigned callback(unsigned n) {
  if (n == 0)
    return 1;
  return 2 * callback(n - 1);
}
int main(void) {
  while (__VERIFIER_nondet_int())
    if (callback(2) != 4)
      reach_error();
}
