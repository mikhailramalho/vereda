// Two sequential loops in main: inductionHeaders orders the second loop's step
// first, so it walks the first loop as a transition and assumes its wrong
// candidate %x.0 in [0,4). Under that assumption the second loop's step holds
// at bound 1. The first loop's step then drops %x.0 in [0,4). Because the
// second loop evaluated the first loop's header, it is affected, must reset
// its retained walk/solver and re-run without the dropped candidate, and the
// base case must find the reachable error.
// RUN: -m32 --k-induction --max-k-step 10 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 10 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate %x.0 in \[0,4\)
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
int main(void) {
  int x = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x < 3);
    x++;
  }
  while (__VERIFIER_nondet_uint()) {
    if (x == 5)
      reach_error();
  }
  return 0;
}
